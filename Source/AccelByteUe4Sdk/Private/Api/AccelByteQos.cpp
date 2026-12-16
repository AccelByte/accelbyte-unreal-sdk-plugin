// Copyright (c) 2020-2022 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#include "Api/AccelByteQos.h"
#include "Core/AccelByteError.h"
#include "Core/AccelByteReport.h"
#include "Core/AccelByteHttpRetryScheduler.h"
#include "Core/AccelByteSettings.h"
#include "Core/AccelByteApiClient.h"
#include "Core/AccelByteInstance.h"
#include "Icmp.h"
#include "Networking.h"
#include "Api/AccelByteQosManagerApi.h"
#include "Core/Ping/AccelBytePing.h"
#include "Async/Async.h"
#include "Async/TaskGraphInterfaces.h"
#include "SocketSubsystem.h"
#include "Algo/AllOf.h"

namespace AccelByte
{
namespace Api
{
static constexpr float AccelByteMaxPing = 9999.0f;

namespace
{
/** How long a host name that failed to resolve is skipped before it is looked up again. */
constexpr double QosResolveFailureBackoffSecs = 60.0;

/**
 * Serializes the blocking host name lookups of every Qos instance in the process.
 * Some platform socket subsystems have a single resolver and fail overlapping lookups,
 * so lookups must never run in parallel, not even between FAccelByteInstances.
 */
FCriticalSection& GetQosResolveMutex()
{
	static FCriticalSection Mutex;
	return Mutex;
}

bool NeedsLookup(FAccelBytePlatform& Platform, FAccelByteModelsQosServer const& Server)
{
	return !Server.Ip.IsEmpty()
		&& !Platform.IsAddressResolved(Server.Ip)
		&& !Platform.IsAddressResolveBackedOff(Server.Ip);
}

/**
 * True for a dotted-quad IPv4 literal that inet_pton accepts on every platform: 4 parts of 1-3 digits, each 0-255, no leading zero.
 * FInternetAddr::SetIp must never see a host name: when inet_pton rejects it, the engine reads the thread's stale last error,
 * and on Windows a non-socket code there hits check(0) in TranslateErrorCode. FIPv4Address::Parse is too lax (it reads "a.b.c.d" as 0.0.0.0).
 */
bool IsCanonicalIpv4Literal(FString const& Address)
{
	TArray<FString> Parts;
	if (Address.ParseIntoArray(Parts, TEXT("."), false) != 4)
	{
		return false;
	}
	return Algo::AllOf(Parts, [](FString const& Part)
	{
		return Part.Len() >= 1
			&& Part.Len() <= 3
			&& Algo::AllOf(Part, [](TCHAR Char) { return FChar::IsDigit(Char); })
			&& (Part.Len() == 1 || Part[0] != TEXT('0'))
			&& FCString::Atoi(*Part) <= 255;
	});
}

/** Blocking. Resolves one server's host name (or parses its IPv4 literal) and caches the address or the failure. */
void ResolveHostNameBlocking(ISocketSubsystem& SocketSubsystem
	, FAccelBytePlatform& Platform
	, FAccelByteModelsQosServer const& Server)
{
	TSharedPtr<FInternetAddr> const ServerAddress = SocketSubsystem.CreateInternetAddr();
	if (!ServerAddress.IsValid())
	{
		return;
	}

	bool bIsAddressValid = false;
	if (IsCanonicalIpv4Literal(Server.Ip))
	{
		ServerAddress->SetIp(*Server.Ip, bIsAddressValid);
	}
	if (!bIsAddressValid)
	{
		// 'Ip' field is actually the domain name in AMS
		FAddressInfoResult const AddressInfo = SocketSubsystem.GetAddressInfo(*Server.Ip
			, nullptr
			, EAddressInfoFlags::Default
			, NAME_None);

		FString ResolvedIp{};
		if (AddressInfo.Results.Num() > 0)
		{
			ResolvedIp = AddressInfo.Results[0].Address->ToString(false);
		}
		if (!ResolvedIp.IsEmpty())
		{
			ServerAddress->SetIp(*ResolvedIp, bIsAddressValid);
		}
		if (!bIsAddressValid)
		{
			UE_LOG(LogAccelByte, Warning, TEXT("Qos: failed to resolve %s, skipping it for %.0f s"), *Server.Ip, QosResolveFailureBackoffSecs);
			Platform.SetAddressResolveFailed(Server.Ip, QosResolveFailureBackoffSecs);
			return;
		}
	}
	ServerAddress->SetPort(Server.Port);
	Platform.SetResolvedAddress(Server.Ip, ServerAddress);
}

/** Blocking. Looks up the servers one after another while holding the process-wide resolve lock. */
void ResolveHostNamesBlocking(FAccelBytePlatform& Platform, TArray<FAccelByteModelsQosServer> const& Servers)
{
	ISocketSubsystem* const SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (SocketSubsystem == nullptr)
	{
		return;
	}

	FScopeLock Lock(&GetQosResolveMutex());
	for (FAccelByteModelsQosServer const& Server : Servers)
	{
		// Check again under the lock: an overlapping refresh may have resolved or failed it while we waited.
		if (NeedsLookup(Platform, Server))
		{
			ResolveHostNameBlocking(*SocketSubsystem, Platform, Server);
		}
	}
}
} // namespace

FRWLock Qos::PollLatenciesHandleMtx;
FDelegateHandleAlias Qos::PollLatenciesHandle;

Qos::Qos(Credentials& InCredentialsRef
	, const Settings& InSettingsRef
	, FAccelByteMessagingSystem& InMessagingSystemRef
	, const QosManagerWPtr InQosManagerWeak
	, TSharedPtr<AccelByte::FApiClient, ESPMode::ThreadSafe> const& InApiClient)
	: CredentialsRef{InCredentialsRef.AsShared()}
	, SettingsRef{InSettingsRef}
	, QosManagerWeak{InQosManagerWeak}
#if ENGINE_MAJOR_VERSION < 5
	, MessagingSystemWPtr{InMessagingSystemRef.AsShared()}
#else
	, MessagingSystemWPtr{InMessagingSystemRef.AsWeak()}
#endif
{
	if (InApiClient.IsValid())
	{
		ExtractPlatformInfo(InApiClient->GetAccelByteInstance().Pin());
	}
}


Qos::Qos(Credentials& InCredentialsRef
	, const Settings& InSettingsRef
	, FAccelByteMessagingSystem& InMessagingSystemRef
	, const QosManagerWPtr InQosManagerWeak
	, FAccelBytePlatformPtr const& InAccelBytePlatform)
	: CredentialsRef{ InCredentialsRef.AsShared() }
	, SettingsRef{ InSettingsRef }
	, QosManagerWeak{ InQosManagerWeak }
#if ENGINE_MAJOR_VERSION < 5
	, MessagingSystemWPtr{ InMessagingSystemRef.AsShared() }
#else
	, MessagingSystemWPtr{ InMessagingSystemRef.AsWeak() }
#endif
	, AccelBytePlatformPtr(InAccelBytePlatform)
{
}

Qos::~Qos()
{
	auto MessagingSystemPtr = MessagingSystemWPtr.Pin();
	if (MessagingSystemPtr.IsValid())
	{
		MessagingSystemPtr->UnsubscribeFromTopic(EAccelByteMessagingTopic::LobbyConnected, LobbyConnectedDelegateHandle);
		LobbyConnectedDelegateHandle.Reset();
	}
	OnLobbyConnectedHandle.Unbind();

	FTickerAlias::GetCoreTicker().RemoveTicker(QosUpdateCheckerHandle);
	QosUpdateCheckerHandle.Reset();
	QosUpdateCheckerTickerDelegate.Unbind();
}

void Qos::SetApiClient(TSharedPtr<AccelByte::FApiClient, ESPMode::ThreadSafe> InApiClient)
{
	if (InApiClient.IsValid())
	{
		ExtractPlatformInfo(InApiClient->GetAccelByteInstance().Pin());
	}
}

void Qos::GetServerLatencies(const THandler<TArray<TPair<FString, float>>>& OnSuccess
                             , const FErrorHandler& OnError)
{
	StartLatencyPollers();

	bool bPingRegionsOnSuccess = true;
	CallGetQosServers(bPingRegionsOnSuccess, OnSuccess, OnError);
}

void Qos::GetActiveServerLatencies(const THandler<TArray<TPair<FString, float>>>& OnSuccess
	, const FErrorHandler& OnError)
{
	const QosManagerPtr QosManagerPtr = QosManagerWeak.Pin();
	if(!QosManagerPtr.IsValid())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("QosManager is invalid!"));
		return;
	}
	
	QosWPtr QosWeak = AsShared();
	QosManagerPtr->GetActiveQosServers(THandler<FAccelByteModelsQosServerList>::CreateLambda(
	[QosWeak, OnSuccess, OnError](const FAccelByteModelsQosServerList Result)
	{
		const auto QosApi = QosWeak.Pin();
		if (!QosApi.IsValid())
		{
			return;
		}

		if (Result.Servers.Num() <= 0)
		{
			OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidResponse), TEXT("No QoS server available!"));
			return;
		}

		QosApi->ResolveServersThen(Result.Servers
			, [OnSuccess, OnError](Qos& Self, TArray<FAccelByteModelsQosServer> const& ResolvedServers)
			{
				Self.PingRegionsSetLatencies(ResolvedServers, OnSuccess, OnError);
			});
	}), OnError);
}

void Qos::CallGetQosServers(const bool bPingRegionsOnSuccess
	, const THandler<TArray<TPair<FString, float>>>& OnPingRegionsSuccess
	, const FErrorHandler& OnError)
{
	const QosManagerPtr QosManagerPtr = QosManagerWeak.Pin();
	if(!QosManagerPtr.IsValid())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("QosManager is invalid!"));
		return;
	}
	
	QosWPtr QosWeak = AsShared();
	QosManagerPtr->GetActiveQosServers(THandler<FAccelByteModelsQosServerList>::CreateLambda(
		[QosWeak, bPingRegionsOnSuccess, OnPingRegionsSuccess, OnError](FAccelByteModelsQosServerList Result)
		{
			const auto QosApi = QosWeak.Pin();
			if (!QosApi.IsValid())
			{
				return;
			}

			QosApi->ResolveServersThen(Result.Servers
				, [bPingRegionsOnSuccess, OnPingRegionsSuccess, OnError](Qos& Self, TArray<FAccelByteModelsQosServer> const& ResolvedServers)
				{
					if (!Self.AccelBytePlatformPtr.IsValid())
					{
						return;
					}

					FAccelByteModelsQosServerList ResolvedServerList{};
					ResolvedServerList.Servers = ResolvedServers;
					Self.AccelBytePlatformPtr->SetQosServers(ResolvedServerList);

					if (bPingRegionsOnSuccess)
					{
						Self.PingRegionsSetLatencies(Self.AccelBytePlatformPtr->GetQosServers(), OnPingRegionsSuccess, OnError);
					}
					else
					{
						auto Latencies = Self.AccelBytePlatformPtr->GetLatencies();
						OnPingRegionsSuccess.ExecuteIfBound(Latencies); // Latencies == Nullable until PingRegionsSetLatencies called once+.
					}
				});
		}), OnError);
}

void Qos::PingRegionsSetLatencies(const TArray<FAccelByteModelsQosServer>& QosServers
	, const THandler<TArray<TPair<FString, float>>>& OnSuccess
	, const FErrorHandler& OnError)
{
#ifdef ACCELBYTE_ACTIVATE_PROFILER
	TRACE_CPUPROFILER_EVENT_SCOPE_STR(TEXT("AccelByteQosPing"));
#endif

	TSharedPtr<FRWLock, ESPMode::ThreadSafe> PingResultMtx = MakeShared<FRWLock, ESPMode::ThreadSafe>();
	TSharedPtr<TArray<TPair<FString, float>>, ESPMode::ThreadSafe> PingResult = MakeShared<TArray<TPair<FString, float>>, ESPMode::ThreadSafe>();
	TArray<FAccelByteModelsQosServer> Servers = QosServers;
	
	Servers.RemoveAllSwap([this](const FAccelByteModelsQosServer& Server) 
		{
			bool ResolvedAddrPresent = false;
			if (AccelBytePlatformPtr.IsValid())
			{
				ResolvedAddrPresent = AccelBytePlatformPtr->IsAddressResolved(Server.Ip);
			}
			return !ResolvedAddrPresent || Server.ResolvedIp.IsEmpty();
		});
	const int32 ServersCount = Servers.Num();

	if (ServersCount <= 0)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Failed to ping because no QoS server"));
	}
	else
	{
		// For each server, ping them and record add to Latency TArray.
		for (const auto& Server : Servers)
		{
			// Ping -> Get the latencies on pong.
			// Must be launched from the main thread
			QosWPtr QosWeak = AsShared();
			FAccelBytePing::SendUdpPing(Server.ResolvedIp, Server.Port, SettingsRef.QosPingTimeout, FPingCompleteDelegate::CreateLambda(
				[ServersCount, PingResult, PingResultMtx, Region = Server.Region, QosWeak, OnSuccess, OnError](const FPingResult& Result)
				{
					bool bAllServersPinged = false;
					{
						FWriteScopeLock Lock(*PingResultMtx);
						// Mutex here
						if (Result.Status == FPingResultStatus::Success)
						{
							float PingDelay = Result.AverageRoundTrip * 1000; // convert to milliseconds
							PingResult->Emplace(TPair<FString, float>(Region, PingDelay));
						}
						else
						{
							PingResult->Emplace(TPair<FString, float>(Region, AccelByteMaxPing));
						}
						// Only the callback that adds the last result goes on, so PingResult is not touched concurrently below.
						bAllServersPinged = PingResult->Num() == ServersCount;
					}

					auto QosApi = QosWeak.Pin();
					if (QosApi.IsValid() && bAllServersPinged)
					{
						if (QosApi->AccelBytePlatformPtr.IsValid())
						{
							// If the lowest ping == AccelByteMaxPing, that means all ping attempts failed
							PingResult->Sort([](const auto& A, const auto& B) {
									return A.Value > B.Value;
								});

							if (PingResult->Num() > 0 && PingResult->Last().Value != AccelByteMaxPing)
							{
								// When all server pinged
								QosApi->AccelBytePlatformPtr->SetLatencies(*PingResult);
								OnSuccess.ExecuteIfBound(*PingResult);
								QosApi->bQosUpdated.store(true, std::memory_order_release);
							}
							else
							{
								// Every ping failed (e.g. no network for a moment): keep the previous latencies instead of caching 9999 for every region.
								OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Failed to ping all servers"));
							}
						}
						else
						{
							OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Failed to ping due to invalid AccelBytePlatform"));
						}
					}
				}));
		}
	}
}

void Qos::InitGetLatenciesScheduler(float LatencyPollIntervalSecs)
{
	const bool bActivateScheduler = LatencyPollIntervalSecs > 0;

	// Always try to clean up poller first
	RemovePollerFromCoreTicker();
	if (!bActivateScheduler)
	{	
		return;
	}

	// Active (>0): ensure min value to prevent flooding
	const float AdjustedSecondsPerTick = LatencyPollIntervalSecs < Settings::MinNumSecsQosLatencyPolling
		? Settings::MinNumSecsQosLatencyPolling
		: LatencyPollIntervalSecs;

	// -----------------------------------
	// Schedule a Latencies refresh poller
	// Loop infinitely, every x seconds, until we tell the delegate to stop via RemoveFromTicker()
	QosWPtr QosWeak = AsShared();
	FWriteScopeLock Lock(PollLatenciesHandleMtx);
	Qos::PollLatenciesHandle = FTickerAlias::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[QosWeak](float DeltaTime)
		{
			const auto QosApi = QosWeak.Pin();

			if (QosApi.IsValid())
			{
				if (QosApi->AccelBytePlatformPtr.IsValid())
				{
					// Also retries the host names that failed to resolve earlier, once their back-off has passed.
					QosApi->ResolveServersThen(QosApi->AccelBytePlatformPtr->GetQosServers()
						, [](Qos& Self, TArray<FAccelByteModelsQosServer> const& ResolvedServers)
						{
							Self.PingRegionsSetLatencies(ResolvedServers, nullptr, nullptr);
						});
				}
			}
			return true;
			
		}), AdjustedSecondsPerTick);
}

void Qos::RemovePollerFromCoreTicker()
{
	// Put lock here, we cannot have dangling tickers
	FWriteScopeLock Lock(PollLatenciesHandleMtx);
	FTickerAlias::GetCoreTicker().RemoveTicker(Qos::PollLatenciesHandle);
	Qos::PollLatenciesHandle.Reset();
}

void Qos::StartLatencyPollers()
{
	// Setup polling schedulers that will consistently refresh Latencies.
	InitGetLatenciesScheduler(SettingsRef.QosLatencyPollIntervalSecs);
}

void Qos::StopLatencyPollers()
{
	RemovePollerFromCoreTicker();
	if (AccelBytePlatformPtr.IsValid())
	{
		AccelBytePlatformPtr->ClearLatencies();
	}
}

bool Qos::AreLatencyPollersActive() const noexcept
{
	FReadScopeLock Lock(PollLatenciesHandleMtx);
	return PollLatenciesHandle.IsValid();
}

TArray<TPair<FString, float>> Qos::GetCachedLatencies()
{
	TArray<TPair<FString, float>> Latencies;
	if (AccelBytePlatformPtr.IsValid())
	{
		Latencies = AccelBytePlatformPtr->GetLatencies();
	}
	return Latencies;
}

void Qos::Startup()
{
	FScopeLock Lock(&StartupMtx);
	if (!bIsStarted)
	{
		OnLobbyConnectedHandle = FOnMessagingSystemReceivedMessage::CreateThreadSafeSP(AsShared(), &Qos::OnLobbyConnected);
		auto MessagingSystemPtr = MessagingSystemWPtr.Pin();
		if (MessagingSystemPtr.IsValid())
		{
			LobbyConnectedDelegateHandle = MessagingSystemPtr->SubscribeToTopic(EAccelByteMessagingTopic::LobbyConnected, OnLobbyConnectedHandle);
		}

		QosUpdateCheckerTickerDelegate = FTickerDelegate::CreateThreadSafeSP(AsShared(), &Qos::CheckQosUpdate);
		QosUpdateCheckerHandle = FTickerAlias::GetCoreTicker().AddTicker(QosUpdateCheckerTickerDelegate, QosUpdateCheckerIntervalSecs);
		bIsStarted = true;
	}
}

void Qos::SendQosLatenciesMessage()
{
	FAccelByteModelsQosRegionLatencies RegionLatencies;
	auto Latencies = GetCachedLatencies();
	if (Latencies.Num() <= 0)
	{
		return;
	}
	for (const auto& Latency : Latencies)
	{
		FAccelByteModelsQosRegionLatency RegionLatency;
		RegionLatency.Region = Latency.Key;
		RegionLatency.Latency = Latency.Value;

		RegionLatencies.Data.Add(RegionLatency);
	}
	auto MessagingSystemPtr = MessagingSystemWPtr.Pin();
	if (MessagingSystemPtr.IsValid())
	{
		MessagingSystemPtr->SendMessage<FAccelByteModelsQosRegionLatencies>(EAccelByteMessagingTopic::QosRegionLatenciesUpdated, RegionLatencies);
	}
}

void Qos::OnLobbyConnected(const FString& Payload)
{
	SendQosLatenciesMessage();
}

bool Qos::CheckQosUpdate(float DeltaTime)
{
	if (bQosUpdated.load(std::memory_order_acquire))
	{
		SendQosLatenciesMessage();
		bQosUpdated.store(false, std::memory_order_release);
	}

	return true;
}

void Qos::FillResolvedAddress(FAccelByteModelsQosServer& InOutServer) const
{
	TSharedPtr<FInternetAddr> const Address = AccelBytePlatformPtr.IsValid()
		? AccelBytePlatformPtr->GetResolvedAddress(InOutServer.Ip)
		: nullptr;
	InOutServer.ResolvedIp = Address.IsValid() ? Address->ToString(false) : FString{};
}

void Qos::ResolveServersThen(TArray<FAccelByteModelsQosServer> Servers, FOnQosServersResolved OnResolved)
{
	FAccelBytePlatformPtr const Platform = AccelBytePlatformPtr;
	if (!Platform.IsValid())
	{
		OnResolved(*this, Servers);
		return;
	}

	TArray<FAccelByteModelsQosServer> const ServersToLookUp = Servers.FilterByPredicate(
		[&Platform](FAccelByteModelsQosServer const& Server)
		{
			return NeedsLookup(*Platform, Server);
		});

	const bool bCanUseWorkerThread = FPlatformProcess::SupportsMultithreading();
	if (ServersToLookUp.Num() == 0 || !bCanUseWorkerThread)
	{
		// Nothing to look up (all cached or backed off), or no worker thread to look up on: finish here.
		if (ServersToLookUp.Num() > 0)
		{
			UE_LOG(LogAccelByte, Warning, TEXT("Qos: no multithreading support, resolving %d QoS host(s) on the calling thread"), ServersToLookUp.Num());
			ResolveHostNamesBlocking(*Platform, ServersToLookUp);
		}
		for (FAccelByteModelsQosServer& Server : Servers)
		{
			FillResolvedAddress(Server);
		}
		OnResolved(*this, Servers);
		return;
	}

	// Lookups block for up to the OS resolver timeout per name, so keep them off the game thread.
	// Use a thread of their own rather than GThreadPool: a lookup waiting on the resolve lock or the
	// resolver would otherwise hold one of the few shared workers for that whole time.
	QosWPtr const QosWeak = AsShared();
	FAccelBytePlatformWPtr const PlatformWeak = Platform;
	Async(EAsyncExecution::Thread
		, [QosWeak, PlatformWeak, ServersToLookUp, Servers, OnResolved]() mutable
		{
			if (FAccelBytePlatformPtr const PinnedPlatform = PlatformWeak.Pin())
			{
				ResolveHostNamesBlocking(*PinnedPlatform, ServersToLookUp);
			}

			// Pinging and the callers' handlers expect the game thread. Move the handlers along so they
			// are also released there.
			FFunctionGraphTask::CreateAndDispatchWhenReady(
				[QosWeak, Servers = MoveTemp(Servers), OnResolved = MoveTemp(OnResolved)]() mutable
				{
					QosPtr const QosApi = QosWeak.Pin();
					if (!QosApi.IsValid())
					{
						return;
					}

					for (FAccelByteModelsQosServer& Server : Servers)
					{
						QosApi->FillResolvedAddress(Server);
					}
					OnResolved(*QosApi, Servers);
				}
				, TStatId()
				, nullptr
				, ENamedThreads::GameThread);
		});
}

void Qos::ExtractPlatformInfo(TSharedPtr<FAccelByteInstance, ESPMode::ThreadSafe> const& InAccelByteInstance)
{
	if (InAccelByteInstance.IsValid())
	{
		AccelBytePlatformPtr = InAccelByteInstance->GetAccelBytePlatform();
	}
}
} // Namespace Api
} // Namespace AccelByte
