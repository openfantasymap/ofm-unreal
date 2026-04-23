#include "FantasyMapsClient.h"

#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"

const FString FFantasyMapsClient::BaseUrl = TEXT("https://static.fantasymaps.org");

FString FFantasyMapsClient::ResolveUrl(const FString& UrlOrPath)
{
	if (UrlOrPath.IsEmpty()) return UrlOrPath;
	if (UrlOrPath.StartsWith(TEXT("http://")) || UrlOrPath.StartsWith(TEXT("https://")))
	{
		return UrlOrPath;
	}
	FString Trimmed = UrlOrPath;
	while (Trimmed.StartsWith(TEXT("/"))) Trimmed = Trimmed.RightChop(1);
	return BaseUrl + TEXT("/") + Trimmed;
}

TFuture<FString> FFantasyMapsClient::GetString(const FString& Url)
{
	TSharedRef<TPromise<FString>, ESPMode::ThreadSafe> Promise = MakeShared<TPromise<FString>, ESPMode::ThreadSafe>();
	TFuture<FString> Future = Promise->GetFuture();

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->OnProcessRequestComplete().BindLambda(
		[Promise](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bOk)
		{
			if (bOk && Resp.IsValid() && EHttpResponseCodes::IsOk(Resp->GetResponseCode()))
			{
				Promise->SetValue(Resp->GetContentAsString());
			}
			else
			{
				Promise->SetValue(FString());
			}
		});
	Request->ProcessRequest();
	return Future;
}

TFuture<TSharedPtr<FTimelineCatalog>> FFantasyMapsClient::GetTimelines()
{
	TSharedRef<TPromise<TSharedPtr<FTimelineCatalog>>, ESPMode::ThreadSafe> Promise =
		MakeShared<TPromise<TSharedPtr<FTimelineCatalog>>, ESPMode::ThreadSafe>();
	TFuture<TSharedPtr<FTimelineCatalog>> Future = Promise->GetFuture();

	const FString Url = BaseUrl + TEXT("/timelines.json");
	TFuture<FString> Body = GetString(Url);
	Body.Next([Promise](FString Json)
	{
		TSharedPtr<FTimelineCatalog> Out = MakeShared<FTimelineCatalog>();
		if (!Json.IsEmpty())
		{
			OFMFantasyMaps::ParseTimelineCatalog(Json, *Out);
		}
		Promise->SetValue(Out);
	});
	return Future;
}

TFuture<TSharedPtr<FMapStyle>> FFantasyMapsClient::GetMap(const FString& MapName)
{
	TSharedRef<TPromise<TSharedPtr<FMapStyle>>, ESPMode::ThreadSafe> Promise =
		MakeShared<TPromise<TSharedPtr<FMapStyle>>, ESPMode::ThreadSafe>();
	TFuture<TSharedPtr<FMapStyle>> Future = Promise->GetFuture();

	if (MapName.IsEmpty())
	{
		Promise->SetValue(nullptr);
		return Future;
	}

	FString Trimmed = MapName;
	while (Trimmed.StartsWith(TEXT("/"))) Trimmed = Trimmed.RightChop(1);
	const FString Url = BaseUrl + TEXT("/") + Trimmed + TEXT("/map.json");

	TFuture<FString> Body = GetString(Url);
	Body.Next([Promise](FString Json)
	{
		if (Json.IsEmpty())
		{
			Promise->SetValue(nullptr);
			return;
		}
		TSharedPtr<FMapStyle> Out = MakeShared<FMapStyle>();
		if (!OFMFantasyMaps::ParseMapStyle(Json, *Out))
		{
			Promise->SetValue(nullptr);
			return;
		}
		Promise->SetValue(Out);
	});
	return Future;
}

TFuture<TSharedPtr<FGeoJsonFeatureCollection>> FFantasyMapsClient::GetGeoJson(const FString& UrlOrPath)
{
	TSharedRef<TPromise<TSharedPtr<FGeoJsonFeatureCollection>>, ESPMode::ThreadSafe> Promise =
		MakeShared<TPromise<TSharedPtr<FGeoJsonFeatureCollection>>, ESPMode::ThreadSafe>();
	TFuture<TSharedPtr<FGeoJsonFeatureCollection>> Future = Promise->GetFuture();

	TFuture<FString> Body = GetString(ResolveUrl(UrlOrPath));
	Body.Next([Promise](FString Json)
	{
		if (Json.IsEmpty())
		{
			Promise->SetValue(nullptr);
			return;
		}
		TSharedPtr<FGeoJsonFeatureCollection> Out = MakeShared<FGeoJsonFeatureCollection>();
		if (!OFMFantasyMaps::ParseFeatureCollection(Json, *Out))
		{
			Promise->SetValue(nullptr);
			return;
		}
		Promise->SetValue(Out);
	});
	return Future;
}
