// Copyright (c) 2021 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#include "Api/AccelByteTurnManagerApi.h"

#include "Icmp.h"
#include "Core/AccelByteError.h"
#include "Core/AccelByteReport.h"
#include "Core/AccelByteHttpRetryScheduler.h"
#include "Core/AccelByteSettings.h"
#include "Core/AccelByteApiClient.h"
#include "Core/AccelByteInstance.h"
#include "Core/Ping/AccelBytePing.h"

namespace AccelByte
{
namespace Api
{
namespace
{
/**
 * Lowest per-ping timeout (seconds) used when choosing a TURN server. QosPingTimeout defaults to 0.6 s,
 * which would drop regions on high-latency links (e.g. satellite), so selection never waits less than this.
 */
constexpr float MinTurnSelectionPingTimeout = 1.f;

/**
 * State for one closest-TURN-server search. Each call owns its own instance, so two searches running
 * at the same time can't overwrite each other's progress.
 */
struct FClosestTurnServerSearch
{
	FAccelByteModelsTurnServer Closest{};
	float FastestRoundTrip{TNumericLimits<float>::Max()};
	bool bFoundReachable{false};
	int32 Remaining{0};
};

/**
 * Pings every server's QoS port and returns the one with the lowest average round trip.
 * Servers that never answered are skipped. If none answered, the first server in the list is
 * returned so the caller can still try to connect, as before.
 * Each server gets the default number of sequential pings, each bounded by PingTimeout, so the
 * whole search takes at most about 3 * PingTimeout (3 s by default) instead of 3 * 10 seconds.
 * Ping results arrive on the game thread, so the shared state needs no lock.
 */
void FindClosestTurnServer(const TArray<FAccelByteModelsTurnServer>& Servers
	, float PingTimeout
	, const THandler<FAccelByteModelsTurnServer>& OnSuccess)
{
	const TSharedRef<FClosestTurnServerSearch, ESPMode::ThreadSafe> Search = MakeShared<FClosestTurnServerSearch, ESPMode::ThreadSafe>();
	Search->Remaining = Servers.Num();
	const FAccelByteModelsTurnServer FirstServer = Servers[0];

	for (const FAccelByteModelsTurnServer& Server : Servers)
	{
		FAccelBytePing::SendUdpPing(*Server.Ip, Server.Qos_port
			, PingTimeout
			, FPingCompleteDelegate::CreateLambda(
				[Search, Server, FirstServer, OnSuccess](FPingResult PingResult)
				{
					const bool bReachable = PingResult.Status == FPingResultStatus::Success && PingResult.Received > 0;
					if (bReachable && PingResult.AverageRoundTrip < Search->FastestRoundTrip)
					{
						Search->FastestRoundTrip = PingResult.AverageRoundTrip;
						Search->Closest = Server;
						Search->bFoundReachable = true;
					}

					Search->Remaining--;
					if (Search->Remaining > 0)
					{
						return;
					}

					if (!Search->bFoundReachable)
					{
						UE_LOG(LogAccelByte, Warning, TEXT("No TURN server answered the QoS ping; falling back to the first server in the list (%s)"), *FirstServer.Region);
						Search->Closest = FirstServer;
					}
					OnSuccess.ExecuteIfBound(Search->Closest);
				}));
	}
}
} // namespace

FAccelByteModelsTurnServerList TurnManager::TurnServers = {};
TArray<TPair<FString, float>> TurnManager::Latencies = {};

TurnManager::TurnManager(Credentials const& InCredentialsRef
	, Settings const& InSettingsRef
	, FHttpRetrySchedulerBase& InHttpRef
	, TSharedPtr<AccelByte::FApiClient, ESPMode::ThreadSafe> const& InApiClient)
	: FApiBase(InCredentialsRef, InSettingsRef, InHttpRef, InApiClient)
{
}

TurnManager::TurnManager(Credentials const& InCredentialsRef
	, Settings const& InSettingsRef
	, FHttpRetrySchedulerBase& InHttpRef
	, FAccelBytePlatformPtr const& InAccelBytePlatform)
	: FApiBase(InCredentialsRef, InSettingsRef, InHttpRef, InAccelBytePlatform)
{
}

TurnManager::~TurnManager()
{
}

FAccelByteTaskWPtr TurnManager::GetTurnServers(THandler<FAccelByteModelsTurnServerList> const& OnSuccess
	, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	const FString Url = FString::Printf(TEXT("%s/public/turn"), *GetTurnManagerServerUrl());

	return HttpClient.ApiRequest(TEXT("GET"), Url, {}, FString(), OnSuccess, OnError);
}

FAccelByteTaskWPtr TurnManager::GetTurnServersV2(THandler<FAccelByteModelsTurnServerList> const& OnSuccess
	, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	const FString Url = FString::Printf(TEXT("%s/turn"), *GetTurnManagerServerUrl());

	return HttpClient.ApiRequest(TEXT("GET"), Url, {}, FString(), OnSuccess, OnError);
}

FAccelByteTaskWPtr TurnManager::GetClosestTurnServer(const THandler<FAccelByteModelsTurnServer>& OnSuccess
	, FErrorHandler const& OnError)
{
	const float PingTimeout = FMath::Max(SettingsRef.QosPingTimeout, MinTurnSelectionPingTimeout);
	return GetTurnServers(THandler<FAccelByteModelsTurnServerList>::CreateLambda(
			[PingTimeout, OnError, OnSuccess](const FAccelByteModelsTurnServerList& Result)
			{
				if (Result.Servers.Num() == 0)
				{
					OnError.ExecuteIfBound(400, TEXT("turn server is empty"));
					return;
				}
				FindClosestTurnServer(Result.Servers, PingTimeout, OnSuccess);
			})
		, FErrorHandler::CreateLambda(
			[OnError](int32 ErrorCode, const FString& ErrorMessage)
			{
				OnError.ExecuteIfBound(ErrorCode, ErrorMessage);
			}));
}

FAccelByteTaskWPtr TurnManager::GetClosestTurnServerV2(const THandler<FAccelByteModelsTurnServer>& OnSuccess
	, FErrorHandler const& OnError)
{
	const float PingTimeout = FMath::Max(SettingsRef.QosPingTimeout, MinTurnSelectionPingTimeout);
	return GetTurnServersV2(THandler<FAccelByteModelsTurnServerList>::CreateLambda(
			[PingTimeout, OnError, OnSuccess](const FAccelByteModelsTurnServerList& Result)
			{
				if (Result.Servers.Num() == 0)
				{
					OnError.ExecuteIfBound(400, TEXT("turn server is empty"));
					return;
				}
				FindClosestTurnServer(Result.Servers, PingTimeout, OnSuccess);
			})
		, FErrorHandler::CreateLambda(
			[OnError](int32 ErrorCode, const FString& ErrorMessage)
			{
				OnError.ExecuteIfBound(ErrorCode, ErrorMessage);
			}));
}

FAccelByteTaskWPtr TurnManager::GetTurnServerLatencyByRegion(const FString& Region,
	THandler<int32> const& OnSuccess, FErrorHandler const& OnError)
{
	return GetTurnServersV2(THandler<FAccelByteModelsTurnServerList>::CreateLambda(
			[OnError, OnSuccess, Region](const FAccelByteModelsTurnServerList& Result)
			{
				if(Result.Servers.Num() == 0)
				{
					OnError.ExecuteIfBound(400, TEXT("Turn server is empty!"));
				}
				else
				{
					const FAccelByteModelsTurnServer* TurnServer = Result.Servers.FindByPredicate([&](const FAccelByteModelsTurnServer& TurnServer)
					{
						return TurnServer.Region == Region;
					});

					if (TurnServer != nullptr)
					{
						FAccelBytePing::SendUdpPing(*TurnServer->Ip, TurnServer->Qos_port
							, 10.0f
							, FPingCompleteDelegate::CreateLambda(
								[OnSuccess](FPingResult PingResult)
								{
									const int32 Milliseconds = FMath::RoundToInt(PingResult.AverageRoundTrip * 1000);
									OnSuccess.ExecuteIfBound(Milliseconds);
								})
						);
					}
					else
					{
						OnError.ExecuteIfBound(400, FString::Printf(TEXT("Turn server with region %s is not found!"), *Region));
					}
				}
			})
		, FErrorHandler::CreateLambda(
			[OnError](int32 ErrorCode, const FString& ErrorMessage)
			{
				OnError.ExecuteIfBound(ErrorCode, ErrorMessage);
			}));
}

FAccelByteTaskWPtr TurnManager::GetTurnCredential(FString const& Region
                                                  , FString const& Ip
                                                  , int Port
                                                  , THandler<FAccelByteModelsTurnServerCredential> const& OnSuccess
                                                  , FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	const FString Url = FString::Printf(TEXT("%s/turn/secret/%s/%s/%d")
		, *GetTurnManagerServerUrl()
		, *Region
		, *Ip
		, Port);

	return HttpClient.ApiRequest(TEXT("GET"), Url, {}, FString(), OnSuccess, OnError);
}

FString TurnManager::GetTurnManagerServerUrl() const
{
	return SettingsRef.TurnManagerServerUrl.IsEmpty()
		? FString::Printf(TEXT("%s/turnmanager"), *SettingsRef.BaseUrl)
		: SettingsRef.TurnManagerServerUrl;
}

FAccelByteTaskWPtr TurnManager::SendMetric(FString const& SelectedTurnServerRegion
		, EP2PConnectionType P2PConnectionType
		, FVoidHandler const& OnSuccess
		, FErrorHandler const& OnError
		, int32 Latency)
{
	FReport::Log(FString(__FUNCTION__));

	const FString Url = FString::Printf(TEXT("%s/metrics/namespaces/%s/connected")
		, *GetTurnManagerServerUrl()
		, *FGenericPlatformHttp::UrlEncode(SettingsRef.Namespace));

	FAccelByteModelsTurnManagerMetric Data;
	Data.Region = SelectedTurnServerRegion;
	Data.Type = FAccelByteUtilities::GetUEnumValueAsString(P2PConnectionType).ToLower();
	if (Latency != INDEX_NONE)
	{
		Data.Latency = Latency;
	}
	
	FString Content = TEXT("");
	TSharedPtr<FJsonObject> Json = FJsonObjectConverter::UStructToJsonObject(Data);
	FAccelByteUtilities::RemoveEmptyFieldsFromJson(Json, FAccelByteUtilities::FieldRemovalFlagNumbersZeroValues);
	TSharedRef<TJsonWriter<>> const Writer = TJsonWriterFactory<>::Create(&Content);
	FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, Content,  OnSuccess, OnError);
}

void TurnManager::GetTurnServerLatencies(const THandler<TArray<TPair<FString, float>>>& OnPingRegionsSuccess
	, const FErrorHandler& OnError)
{
	TurnManagerWPtr TurnManagerWeak = AsShared();
	GetTurnServersV2(THandler<FAccelByteModelsTurnServerList>::CreateLambda(
		[TurnManagerWeak, OnPingRegionsSuccess, OnError](const FAccelByteModelsTurnServerList Result)
		{
			TurnManager::TurnServers = Result; // Cache for the session

			const auto TurnManagerPtr = TurnManagerWeak.Pin();
			if (TurnManagerPtr.IsValid())
			{
				TurnManagerPtr->PingRegionsSetLatencies(TurnManager::TurnServers, OnPingRegionsSuccess, OnError);
			}
		}), OnError);
}

const TArray<TPair<FString, float>>& TurnManager::GetCachedLatencies()
{
	return TurnManager::Latencies;
}

void TurnManager::PingRegionsSetLatencies(const FAccelByteModelsTurnServerList& TurnServerList
                                          , const THandler<TArray<TPair<FString, float>>>& OnSuccess
                                          , const FErrorHandler& OnError) const
{
	TSharedRef<TArray<TPair<FString, float>>> SuccessLatencies = MakeShared<TArray<TPair<FString, float>>>();
	TSharedRef<TArray<FString>> FailedLatencies = MakeShared<TArray<FString>>();

	int32 Count = TurnServerList.Servers.Num();
	
	if (Count > 0)
	{
		// For each server, ping them and record add to Latency TArray.
		for (int count = 0; count < TurnServerList.Servers.Num(); count++)
		{
			auto Server = TurnServerList.Servers[count];
			FString Region = Server.Region;

			// Ping -> Get the latencies on pong.
			FAccelBytePing::SendUdpPing(Server.Ip, Server.Qos_port, SettingsRef.QosPingTimeout, FPingCompleteDelegate::CreateLambda(
				[Count, SuccessLatencies, FailedLatencies, Region, OnSuccess, OnError](const FPingResult& PingResult)
				{
					if (PingResult.Status == FPingResultStatus::Success)
					{
						float PingDelay = PingResult.AverageRoundTrip * 1000; // convert to milliseconds
						SuccessLatencies->Add(TPair<FString, float>(Region, PingDelay));
					}
					else
					{
						FailedLatencies->Add(Region);
					}

					int TotalLatencies = SuccessLatencies->Num() + FailedLatencies->Num();
					if (Count == TotalLatencies)
					{
						TurnManager::Latencies.Empty();
						TurnManager::Latencies.Append(*SuccessLatencies);

						if (SuccessLatencies->Num() > 0)
						{
							OnSuccess.ExecuteIfBound(*SuccessLatencies);
						}
						else
						{
							OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Failed to ping all servers"));
						}
					}
				}));
		}
	}
	else
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Failed to ping because no QoS server"));
	}
}

} // Namespace Api
} // Namespace AccelByte
