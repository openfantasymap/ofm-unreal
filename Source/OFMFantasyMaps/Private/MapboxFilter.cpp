#include "MapboxFilter.h"

#include "Misc/DefaultValueHelper.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	bool EvaluateNode(const FJsonValuePtr& Token, const FGeoJsonFeature& F);

	bool TryNumber(const FJsonValuePtr& T, double& OutValue)
	{
		OutValue = 0.0;
		if (!T.IsValid()) return false;
		if (T->Type == EJson::Number)
		{
			OutValue = T->AsNumber();
			return true;
		}
		if (T->Type == EJson::String)
		{
			const FString S = T->AsString();
			return FDefaultValueHelper::ParseDouble(S, OutValue);
		}
		return false;
	}

	FString TokenToString(const FJsonValuePtr& T)
	{
		if (!T.IsValid()) return FString();
		switch (T->Type)
		{
			case EJson::String: return T->AsString();
			case EJson::Number: return LexToString(T->AsNumber());
			case EJson::Boolean: return T->AsBool() ? TEXT("true") : TEXT("false");
			case EJson::Null: return FString();
			default:
			{
				FString Out;
				auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
				FJsonSerializer::Serialize(T.ToSharedRef(), FString(), Writer);
				return Out;
			}
		}
	}

	bool TokensEqual(const FJsonValuePtr& A, const FJsonValuePtr& B)
	{
		const bool AValid = A.IsValid() && A->Type != EJson::Null;
		const bool BValid = B.IsValid() && B->Type != EJson::Null;
		if (!AValid && !BValid) return true;
		if (!AValid || !BValid) return false;

		double An, Bn;
		if (TryNumber(A, An) && TryNumber(B, Bn))
		{
			return FMath::Abs(An - Bn) < 1e-9;
		}
		return TokenToString(A) == TokenToString(B);
	}

	bool TokenTruthy(const FJsonValuePtr& T)
	{
		if (!T.IsValid()) return false;
		if (T->Type == EJson::Boolean) return T->AsBool();
		if (T->Type == EJson::Null) return false;
		return true;
	}

	bool PropertyPresent(const FJsonValuePtr& KeyToken, const FGeoJsonFeature& F);
	FJsonValuePtr ResolveExpression(const FJsonValuePtr& Token, const FGeoJsonFeature& F);

	FJsonValuePtr GetProperty(const TSharedPtr<FJsonObject>& Props, const FString& Key)
	{
		if (!Props.IsValid()) return nullptr;
		const TSharedPtr<FJsonValue>* V = Props->Values.Find(Key);
		return V ? *V : nullptr;
	}

	FJsonValuePtr ResolveLeft(const FJsonValuePtr& Token, const FGeoJsonFeature& F)
	{
		if (!Token.IsValid()) return nullptr;
		if (Token->Type == EJson::Array) return ResolveExpression(Token, F);
		const FString S = TokenToString(Token);
		if (S == TEXT("$type"))
		{
			return MakeShared<FJsonValueString>(F.Geometry.Type);
		}
		if (S == TEXT("$id"))
		{
			return F.Id;
		}
		return GetProperty(F.Properties, S);
	}

	FJsonValuePtr ResolveRight(const FJsonValuePtr& Token, const FGeoJsonFeature& F)
	{
		if (Token.IsValid() && Token->Type == EJson::Array)
		{
			const TArray<FJsonValuePtr>& Arr = Token->AsArray();
			if (Arr.Num() > 0)
			{
				const FString Op = TokenToString(Arr[0]);
				if (Op == TEXT("literal"))
				{
					return Arr.Num() > 1 ? Arr[1] : nullptr;
				}
				return ResolveExpression(Token, F);
			}
		}
		return Token;
	}

	FJsonValuePtr ResolveExpression(const FJsonValuePtr& Token, const FGeoJsonFeature& F)
	{
		if (!Token.IsValid() || Token->Type != EJson::Array) return Token;
		const TArray<FJsonValuePtr>& Arr = Token->AsArray();
		if (Arr.Num() == 0) return Token;
		const FString Op = TokenToString(Arr[0]);

		if (Op == TEXT("get"))
		{
			return Arr.Num() > 1 ? GetProperty(F.Properties, TokenToString(Arr[1])) : nullptr;
		}
		if (Op == TEXT("geometry-type"))
		{
			return MakeShared<FJsonValueString>(F.Geometry.Type);
		}
		if (Op == TEXT("id"))
		{
			return F.Id;
		}
		if (Op == TEXT("literal"))
		{
			return Arr.Num() > 1 ? Arr[1] : nullptr;
		}
		if (Op == TEXT("has"))
		{
			const bool bPresent = Arr.Num() > 1 && PropertyPresent(Arr[1], F);
			return MakeShared<FJsonValueBoolean>(bPresent);
		}
		return Token;
	}

	bool PropertyPresent(const FJsonValuePtr& KeyToken, const FGeoJsonFeature& F)
	{
		if (!KeyToken.IsValid()) return false;
		if (KeyToken->Type == EJson::Array)
		{
			const FJsonValuePtr V = ResolveExpression(KeyToken, F);
			return V.IsValid() && V->Type != EJson::Null;
		}
		const FString Key = TokenToString(KeyToken);
		if (Key == TEXT("$type")) return !F.Geometry.Type.IsEmpty();
		if (Key == TEXT("$id")) return F.Id.IsValid();
		if (!F.Properties.IsValid()) return false;
		const TSharedPtr<FJsonValue>* V = F.Properties->Values.Find(Key);
		return V && V->IsValid() && (*V)->Type != EJson::Null;
	}

	bool ArgsEqual(const TArray<FJsonValuePtr>& Arr, const FGeoJsonFeature& F)
	{
		if (Arr.Num() < 3) return true;
		const FJsonValuePtr A = ResolveLeft(Arr[1], F);
		const FJsonValuePtr B = ResolveRight(Arr[2], F);
		return TokensEqual(A, B);
	}

	template<typename CmpT>
	bool NumCmp(const TArray<FJsonValuePtr>& Arr, const FGeoJsonFeature& F, CmpT Cmp)
	{
		if (Arr.Num() < 3) return false;
		double A, B;
		if (!TryNumber(ResolveLeft(Arr[1], F), A)) return false;
		if (!TryNumber(ResolveRight(Arr[2], F), B)) return false;
		return Cmp(A, B);
	}

	bool InOp(const TArray<FJsonValuePtr>& Arr, const FGeoJsonFeature& F, bool bPresent)
	{
		if (Arr.Num() < 2) return !bPresent;
		const FJsonValuePtr Value = ResolveLeft(Arr[1], F);
		for (int32 I = 2; I < Arr.Num(); ++I)
		{
			const FJsonValuePtr& Candidate = Arr[I];
			if (Candidate.IsValid() && Candidate->Type == EJson::Array)
			{
				const TArray<FJsonValuePtr>& Inner = Candidate->AsArray();
				if (Inner.Num() >= 2 && TokenToString(Inner[0]) == TEXT("literal")
					&& Inner[1].IsValid() && Inner[1]->Type == EJson::Array)
				{
					for (const auto& Item : Inner[1]->AsArray())
					{
						if (TokensEqual(Value, Item)) return bPresent;
					}
					continue;
				}
			}
			if (TokensEqual(Value, Candidate)) return bPresent;
		}
		return !bPresent;
	}

	bool MatchOp(const TArray<FJsonValuePtr>& Arr, const FGeoJsonFeature& F)
	{
		if (Arr.Num() < 4) return false;
		const FJsonValuePtr Input = ResolveExpression(Arr[1], F);
		for (int32 I = 2; I + 1 < Arr.Num(); I += 2)
		{
			const FJsonValuePtr& Labels = Arr[I];
			const FJsonValuePtr& Output = Arr[I + 1];
			bool bMatch = false;
			if (Labels.IsValid() && Labels->Type == EJson::Array)
			{
				for (const auto& L : Labels->AsArray())
				{
					if (TokensEqual(Input, L)) { bMatch = true; break; }
				}
			}
			else
			{
				bMatch = TokensEqual(Input, Labels);
			}
			if (bMatch) return TokenTruthy(Output);
		}
		return (Arr.Num() % 2 == 1) && TokenTruthy(Arr.Last());
	}

	bool EvaluateNode(const FJsonValuePtr& Token, const FGeoJsonFeature& F)
	{
		if (!Token.IsValid()) return true;
		if (Token->Type == EJson::Boolean) return Token->AsBool();
		if (Token->Type != EJson::Array) return true;
		const TArray<FJsonValuePtr>& Arr = Token->AsArray();
		if (Arr.Num() == 0) return true;
		const FString Op = TokenToString(Arr[0]);

		if (Op == TEXT("all"))
		{
			for (int32 I = 1; I < Arr.Num(); ++I) if (!EvaluateNode(Arr[I], F)) return false;
			return true;
		}
		if (Op == TEXT("any"))
		{
			for (int32 I = 1; I < Arr.Num(); ++I) if (EvaluateNode(Arr[I], F)) return true;
			return false;
		}
		if (Op == TEXT("none"))
		{
			for (int32 I = 1; I < Arr.Num(); ++I) if (EvaluateNode(Arr[I], F)) return false;
			return true;
		}
		if (Op == TEXT("!")) return Arr.Num() > 1 && !EvaluateNode(Arr[1], F);

		if (Op == TEXT("==")) return ArgsEqual(Arr, F);
		if (Op == TEXT("!=")) return !ArgsEqual(Arr, F);
		if (Op == TEXT("<"))  return NumCmp(Arr, F, [](double A, double B) { return A < B; });
		if (Op == TEXT("<=")) return NumCmp(Arr, F, [](double A, double B) { return A <= B; });
		if (Op == TEXT(">"))  return NumCmp(Arr, F, [](double A, double B) { return A > B; });
		if (Op == TEXT(">=")) return NumCmp(Arr, F, [](double A, double B) { return A >= B; });

		if (Op == TEXT("in"))  return InOp(Arr, F, true);
		if (Op == TEXT("!in")) return InOp(Arr, F, false);

		if (Op == TEXT("has"))  return Arr.Num() > 1 && PropertyPresent(Arr[1], F);
		if (Op == TEXT("!has")) return Arr.Num() > 1 && !PropertyPresent(Arr[1], F);

		if (Op == TEXT("match")) return MatchOp(Arr, F);
		return true;
	}
}

bool FMapboxFilter::Evaluate(const TArray<TSharedPtr<FJsonValue>>& Filter, const FGeoJsonFeature& Feature)
{
	if (Filter.Num() == 0) return true;
	TSharedPtr<FJsonValue> Wrapper = MakeShared<FJsonValueArray>(Filter);
	return EvaluateNode(Wrapper, Feature);
}
