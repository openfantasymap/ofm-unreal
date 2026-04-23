#include "Triangulator.h"

#include "Algo/Reverse.h"

namespace OFMFantasyMaps
{
	static double SignedArea(const TArray<FVector2D>& P)
	{
		double A = 0.0;
		const int32 N = P.Num();
		for (int32 I = N - 1, J = 0; J < N; I = J++)
		{
			A += (double)P[I].X * P[J].Y - (double)P[J].X * P[I].Y;
		}
		return A * 0.5;
	}

	static bool InsideTriangle(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& P)
	{
		const double AX = C.X - B.X, AY = C.Y - B.Y;
		const double BX = A.X - C.X, BY = A.Y - C.Y;
		const double CX = B.X - A.X, CY = B.Y - A.Y;
		const double APX = P.X - A.X, APY = P.Y - A.Y;
		const double BPX = P.X - B.X, BPY = P.Y - B.Y;
		const double CPX = P.X - C.X, CPY = P.Y - C.Y;
		const double ACrossBp = AX * BPY - AY * BPX;
		const double CCrossAp = CX * APY - CY * APX;
		const double BCrossCp = BX * CPY - BY * CPX;
		return ACrossBp >= 0.0 && BCrossCp >= 0.0 && CCrossAp >= 0.0;
	}

	static bool Snip(const TArray<FVector2D>& P, int32 U, int32 V, int32 W, int32 N, const TArray<int32>& Idx)
	{
		const FVector2D& A = P[Idx[U]];
		const FVector2D& B = P[Idx[V]];
		const FVector2D& C = P[Idx[W]];
		if (UE_DOUBLE_SMALL_NUMBER > ((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)))
		{
			return false;
		}
		for (int32 I = 0; I < N; ++I)
		{
			if (I == U || I == V || I == W) continue;
			if (InsideTriangle(A, B, C, P[Idx[I]])) return false;
		}
		return true;
	}

	TArray<int32> Triangulate(const TArray<FVector2D>& Points)
	{
		TArray<int32> Indices;
		const int32 N = Points.Num();
		if (N < 3) return Indices;

		TArray<int32> V;
		V.SetNumUninitialized(N);
		if (SignedArea(Points) > 0.0)
		{
			for (int32 I = 0; I < N; ++I) V[I] = I;
		}
		else
		{
			for (int32 I = 0; I < N; ++I) V[I] = N - 1 - I;
		}

		int32 Nv = N;
		int32 Count = 2 * Nv;
		for (int32 v = Nv - 1; Nv > 2;)
		{
			if (Count-- <= 0) return Indices;

			int32 U = v;
			if (Nv <= U) U = 0;
			v = U + 1;
			if (Nv <= v) v = 0;
			int32 W = v + 1;
			if (Nv <= W) W = 0;

			if (Snip(Points, U, v, W, Nv, V))
			{
				const int32 A = V[U], B = V[v], C = V[W];
				Indices.Add(A); Indices.Add(B); Indices.Add(C);
				for (int32 s = v, t = v + 1; t < Nv; ++s, ++t) V[s] = V[t];
				--Nv;
				Count = 2 * Nv;
			}
		}

		Algo::Reverse(Indices);
		return Indices;
	}
}
