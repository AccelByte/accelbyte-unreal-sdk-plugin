// Copyright (c) 2024 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#include "Core/AccelByteInstance.h"

#include "AccelByteUe4SdkModule.h"

FAccelByteInstance::FAccelByteInstance(class AccelByte::Settings& InSettings
	, class AccelByte::ServerSettings& InServerSettings
	, TSharedPtr<AccelByte::IAccelByteDataStorage> InLocalDataStorage
	, AccelByte::FAccelByteTimeManagerPtr InTimeManager
	, int32 RegistryIndex)
	: Settings(MakeShared<AccelByte::Settings, ESPMode::ThreadSafe>(InSettings))
	, ServerSettings(MakeShared<AccelByte::ServerSettings, ESPMode::ThreadSafe>(InServerSettings))
	, PlatformPtr(nullptr)
	, LocalDataStorage(InLocalDataStorage)
	, Index(RegistryIndex)
{
	if (!InServerSettings.BaseUrl.IsEmpty())
	{
		PlatformPtr = IAccelByteUe4SdkModuleInterface::Get().GetAccelBytePlatform(ServerSettings);
	}
	else if (!InSettings.BaseUrl.IsEmpty())
	{
		PlatformPtr = IAccelByteUe4SdkModuleInterface::Get().GetAccelBytePlatform(Settings);
	}
	FlightId = FGuid::NewGuid().ToString().ToLower();
	DeviceId = GenerateDeviceId(Index);
	EncodedDeviceId = FAccelByteUtilities::EncodeHMACBase64(DeviceId, Settings->PublisherNamespace);
}

FAccelByteInstance::~FAccelByteInstance()
{
	ClearApiClient();
	ClearServerApiClient();

	{
		FScopeLock Lock (&EnvChangeHandleMtx);
		if(OnEnvironmentChangeHandle.IsValid() && IAccelByteUe4SdkModuleInterface::IsAvailable())
		{
			IAccelByteUe4SdkModuleInterface::Get().OnEnvironmentChanged().Remove(OnEnvironmentChangeHandle);
		}
	}

	{
		FScopeLock Lock (&OnDestroyedDelegateMtx);
		if (OnDestroyedDelegate.IsBound())
		{
			OnDestroyedDelegate.Broadcast(Index);
			OnDestroyedDelegate.Clear();
		}
	}
}

AccelByte::FApiClientPtr FAccelByteInstance::GetApiClient(FString const& Key, bool bCreateIfNotFound /* = true */)
{
	FScopeLock Lock(&ApiClientMtx);
	if(ApiClients.Contains(Key))
	{
		return ApiClients[Key];
	}
	else 
	{
		if (!bCreateIfNotFound)
		{
			return nullptr;
		}

		AccelByte::FApiClientPtr NewClient = nullptr;
		{
			AccelByte::SettingsPtr SettingsBuf;
			{
				FReadScopeLock SettingsReadLock(SettingsMtx);
				SettingsBuf = Settings;
			}
			NewClient = MakeShared<AccelByte::FApiClient, ESPMode::ThreadSafe>(SettingsBuf, PlatformPtr->GetTimeManager(), AsShared());
		}
		if(!NewClient.IsValid())
		{
			return nullptr;
		}
		NewClient->Init();

		if(!IsRunningDedicatedServer())
		{
			// Only do QoS latency check if not disabled in settings
			if(!NewClient->Settings->bDisableAutoGetQosLatencies)
			{
				TSharedPtr<AccelByte::Api::Qos, ESPMode::ThreadSafe> QoSApi = NewClient->GetQosApi().Pin();
				if(QoSApi.IsValid())
				{
					QoSApi->GetServerLatencies(nullptr, nullptr);
				}
			}
		}
		ApiClients.Emplace(Key, NewClient);
		return ApiClients[Key];
	}
}

bool FAccelByteInstance::RegisterApiClient(FString const& Key, AccelByte::FApiClientPtr ApiClient)
{
	FScopeLock Lock(&ApiClientMtx);
	if (!Key.IsEmpty())
	{
		ApiClients.Add(Key, ApiClient);
		return true;
	}
	else
	{
		return false;
	}
}

bool FAccelByteInstance::RemoveApiClient(const FString& Key)
{
	FScopeLock Lock(&ApiClientMtx);
	if (!Key.IsEmpty())
	{
		const int32 RemovedNum = ApiClients.Remove(Key);
		return RemovedNum > 0;
	}
	else 
	{
		return false;
	}
}

void FAccelByteInstance::ClearApiClient()
{
	FScopeLock Lock(&ApiClientMtx);
	for (auto& ApiClient : ApiClients)
	{
		ApiClient.Value.Reset();
	}
	ApiClients.Empty();
}

void FAccelByteInstance::ClearServerApiClient()
{
	FScopeLock Lock(&ServerApiClientMtx);
	for (auto& ServerApiClient : ServerApiClients)
	{
		ServerApiClient.Value.Reset();
	}
	ServerApiClients.Empty();
}

AccelByte::FServerApiClientPtr FAccelByteInstance::GetServerApiClient(FString const& Key)
{
	FScopeLock Lock(&ServerApiClientMtx);
	if(ServerApiClients.Contains(Key))
	{
		return ServerApiClients[Key];
	}
	else
	{
		AccelByte::FServerApiClientPtr NewClient = nullptr;
		{
			AccelByte::ServerSettingsPtr ServerSettingsBuf;
			{
				FReadScopeLock SettingsReadLock(SettingsMtx);
				ServerSettingsBuf = ServerSettings;
			}
			NewClient = MakeShared<AccelByte::FServerApiClient, ESPMode::ThreadSafe>(ServerSettingsBuf, PlatformPtr->GetTimeManager(), AsShared());
		}
		if(!NewClient.IsValid())
		{
			return nullptr;
		}
		NewClient->Init();

		if (IsRunningDedicatedServer())
		{
			if (NewClient->ServerSettings->bServerUseAMS)
			{
				if (!NewClient->ServerSettings->LoadAMSSettings())
				{
					UE_LOG(LogAccelByte, Log, TEXT("Dedicated server could not connect to AMS. Some mandatory settings were not configured correctly."));
				}
				else
				{
					NewClient->ServerAMS.Connect();
				}
			}
			else 
			{
				UE_LOG(LogAccelByte, Log, TEXT("Dedicated server will NOT use AMS because the feature flag is not enabled. Please configure bServerUseAMS to use AMS."));
			}
		}
		ServerApiClients.Emplace(Key, NewClient);
		return ServerApiClients[Key];
	}
}

bool FAccelByteInstance::RemoveServerApiClient(const FString& Key)
{
	FScopeLock Lock(&ServerApiClientMtx);
	if (!Key.IsEmpty())
	{
		const int32 RemovedNum = ServerApiClients.Remove(Key);
		return RemovedNum > 0;
	}
	else 
	{
		return false;
	}
}

void FAccelByteInstance::AddOnDestroyedDelegate(TFunction<void(uint32)> Fn)
{
	FScopeLock Lock(&OnDestroyedDelegateMtx);
	OnDestroyedDelegate.AddLambda(MoveTemp(Fn));
}

void FAccelByteInstance::OnSettingsEnvironmentChanges(ESettingsEnvironment SettingsEnvironment)
{
	// Scope the write lock narrowly: TimeManager::GetServerTime (kicked off by the async
	// platform ops below) may invoke ProcessRequest synchronously under certain HTTP scheduler
	// configurations or in tests with a mocked transport. If any code reached from that callback
	// re-acquires SettingsMtx (e.g. via GetSettings / GetServerSettings), the game thread would
	// deadlock against the still-held write lock.
	FString NewBasicServerUrl;
	FString OldClientId;
	FString OldClientSecret;
	FString NewClientId;
	FString NewClientSecret;
	FString OldServerClientId;
	FString OldServerClientSecret;
	FString NewServerClientId;
	FString NewServerClientSecret;
	bool bQosSourceChanged = false;
	bool bPublisherNamespaceChanged = false;
	bool bAutoGetQosLatencies = false;
	{
		FWriteScopeLock WriteLock(SettingsMtx);
		OldClientId = Settings->ClientId;
		OldClientSecret = Settings->ClientSecret;
		OldServerClientId = ServerSettings->ClientId;
		OldServerClientSecret = ServerSettings->ClientSecret;
		const FString OldQosManagerServerUrl = Settings->QosManagerServerUrl;
		const FString OldNamespace = Settings->Namespace;
		const FString OldPublisherNamespace = Settings->PublisherNamespace;

		Settings->Reset(SettingsEnvironment);
		ServerSettings->Reset(SettingsEnvironment);

		// Copy out the freshly-resolved values while we still hold the lock so the post-release
		// reads below aren't racing with another concurrent Reset.
		NewBasicServerUrl = Settings->BasicServerUrl;
		NewClientId = Settings->ClientId;
		NewClientSecret = Settings->ClientSecret;
		NewServerClientId = ServerSettings->ClientId;
		NewServerClientSecret = ServerSettings->ClientSecret;
		bQosSourceChanged = !Settings->QosManagerServerUrl.Equals(OldQosManagerServerUrl, ESearchCase::CaseSensitive)
			|| !Settings->Namespace.Equals(OldNamespace, ESearchCase::CaseSensitive);
		bAutoGetQosLatencies = !Settings->bDisableAutoGetQosLatencies;

		// The encoded device ID is keyed by the publisher namespace, which can differ per environment.
		bPublisherNamespaceChanged = !Settings->PublisherNamespace.Equals(OldPublisherNamespace, ESearchCase::CaseSensitive);
		if (bPublisherNamespaceChanged)
		{
			EncodedDeviceId = FAccelByteUtilities::EncodeHMACBase64(DeviceId, Settings->PublisherNamespace);
		}
	}

	// The Platform's TimeManager caches BasicServerUrl at construction. If the environment
	// switch happens AFTER FAccelByteInstance / FAccelBytePlatform are constructed (the
	// common case in packaged builds where SDK init runs before the game's environment
	// selection), the cached URL is stale or empty - every subsequent GetServerTime() call
	// would fail with "BasicServerUrl is empty" and TOTP generation would silently fall back
	// to the local OS clock. Push the freshly-resolved URL into the TimeManager and kick off
	// a new sync attempt against it.
	//
	// RestartTimeSync() is used (not AttemptTimeSyncWithRetry directly): the constructor's
	// deferred sync may still be in flight, in which case the re-entry guard inside
	// AttemptTimeSyncWithRetry would skip this call. RestartTimeSync explicitly supersedes
	// any in-flight chain so the URL we just pushed gets its own fresh attempt.
	if (PlatformPtr.IsValid())
	{
		if (auto TimeManager = PlatformPtr->GetTimeManager())
		{
			TimeManager->SetBasicServerUrl(NewBasicServerUrl);
		}
		PlatformPtr->RestartTimeSync();

		// QoS servers and latencies were fetched from the previous environment's QoS manager.
		if (bQosSourceChanged)
		{
			PlatformPtr->SetQosServers(FAccelByteModelsQosServerList{});
			PlatformPtr->ClearLatencies();
		}
	}

	// Clients created before the switch still hold the previous environment's client credentials
	// and device identity. Bring them in line with what a client created now would get. Client
	// credentials are only replaced while they are still the previous environment's configured ones,
	// so credentials the game set itself survive.
	const bool bClientCredentialsChanged = !NewClientId.Equals(OldClientId, ESearchCase::CaseSensitive)
		|| !NewClientSecret.Equals(OldClientSecret, ESearchCase::CaseSensitive);
	const bool bServerClientCredentialsChanged = !NewServerClientId.Equals(OldServerClientId, ESearchCase::CaseSensitive)
		|| !NewServerClientSecret.Equals(OldServerClientSecret, ESearchCase::CaseSensitive);
	const FString NewDeviceId = GetDeviceId();
	const FString NewMacAddress = GetMacAddress(true);
	AccelByte::FApiClientPtr QosRefreshClient = nullptr;
	{
		FScopeLock Lock(&ApiClientMtx);
		for (auto const& ApiClientPair : ApiClients)
		{
			AccelByte::FApiClientPtr const& ApiClient = ApiClientPair.Value;
			if (!ApiClient.IsValid())
			{
				continue;
			}
			if (bClientCredentialsChanged
				&& ApiClient->CredentialsRef->GetOAuthClientId().Equals(OldClientId, ESearchCase::CaseSensitive)
				&& ApiClient->CredentialsRef->GetOAuthClientSecret().Equals(OldClientSecret, ESearchCase::CaseSensitive))
			{
				ApiClient->CredentialsRef->SetClientCredentials(NewClientId, NewClientSecret);
			}
			if (bPublisherNamespaceChanged)
			{
				if (const AccelByte::Api::UserPtr UserApi = ApiClient->GetUserApi().Pin())
				{
					UserApi->SetDeviceIdentity(NewDeviceId, NewMacAddress);
				}
			}
			if (!QosRefreshClient.IsValid())
			{
				QosRefreshClient = ApiClient;
			}
		}
	}
	if (bServerClientCredentialsChanged)
	{
		FScopeLock Lock(&ServerApiClientMtx);
		for (auto const& ServerApiClientPair : ServerApiClients)
		{
			AccelByte::FServerApiClientPtr const& ServerApiClient = ServerApiClientPair.Value;
			if (ServerApiClient.IsValid()
				&& ServerApiClient->ServerCredentialsRef->GetOAuthClientId().Equals(OldServerClientId, ESearchCase::CaseSensitive)
				&& ServerApiClient->ServerCredentialsRef->GetOAuthClientSecret().Equals(OldServerClientSecret, ESearchCase::CaseSensitive))
			{
				ServerApiClient->ServerCredentialsRef->SetClientCredentials(NewServerClientId, NewServerClientSecret);
			}
		}
	}

	// Refill the QoS cache from the new environment, as GetApiClient does for a new client.
	if (bQosSourceChanged && bAutoGetQosLatencies && QosRefreshClient.IsValid() && !IsRunningDedicatedServer())
	{
		if (const AccelByte::Api::QosPtr QosApi = QosRefreshClient->GetQosApi().Pin())
		{
			QosApi->GetServerLatencies(nullptr, nullptr);
		}
	}
}

void FAccelByteInstance::SetEnvironmentChangeDelegate()
{
	FScopeLock Lock(&EnvChangeHandleMtx);
	OnEnvironmentChangeHandle = IAccelByteUe4SdkModuleInterface::Get().OnEnvironmentChanged().AddThreadSafeSP(AsShared(), &FAccelByteInstance::OnSettingsEnvironmentChanges);
}

AccelByte::SettingsPtr FAccelByteInstance::GetSettings() const
{
	FReadScopeLock ReadLock(SettingsMtx);
	return Settings;
}

AccelByte::ServerSettingsPtr FAccelByteInstance::GetServerSettings() const
{
	FReadScopeLock ReadLock(SettingsMtx);
	return ServerSettings;
}

AccelByte::FAccelBytePlatformPtr FAccelByteInstance::GetAccelBytePlatform() const
{
	return PlatformPtr;
}

TWeakPtr<AccelByte::FAccelByteTimeManager, ESPMode::ThreadSafe> FAccelByteInstance::GetTimeManager() const
{
	return PlatformPtr->GetTimeManager();
}

FString FAccelByteInstance::GetFlightId() const
{
	return FlightId;
}

FString FAccelByteInstance::GetDeviceId(bool bIsEncoded /*= true*/) const
{
	if(bIsEncoded)
	{
		// Rewritten on environment switch.
		FReadScopeLock ReadLock(SettingsMtx);
		return EncodedDeviceId;
	}
	return DeviceId;
}

FString FAccelByteInstance::GetMacAddress(bool bEncoded) const
{
	FString MacAddressString = TEXT("");
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
		const TArray<uint8> MacAddr = FPlatformMisc::GetMacAddress();
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	for (auto it = MacAddr.begin(); it != MacAddr.end(); ++it)
	{
		MacAddressString += FString::Printf(TEXT("%02x"), *it);
	}

	FReadScopeLock ReadLock(SettingsMtx);
	return (bEncoded && !MacAddressString.IsEmpty()) ? FAccelByteUtilities::EncodeHMACBase64(MacAddressString, Settings->PublisherNamespace) : MacAddressString;
}

FString FAccelByteInstance::GenerateDeviceId(int32 InIndex)
{
	FString Output = FString();

	FString PlatformDeviceId = FPlatformMisc::GetDeviceId();
	if (PlatformDeviceId.IsEmpty())
	{
		bool bIsCached = false;
		LocalDataStorage->GetItem(FAccelByteUtilities::AccelByteStoredKeyDeviceId()
			, THandler<TPair<FString, FString>>::CreateLambda(
				[&Output, &bIsCached](TPair<FString, FString> SavedDeviceId)
				{
					if (SavedDeviceId.Key.IsEmpty() || SavedDeviceId.Value.IsEmpty())
					{
						return;
					}
					Output = SavedDeviceId.Value;
					bIsCached = true;

				})
			, FAccelByteUtilities::GetCacheFilenameGeneralPurpose());
		if (!bIsCached)
		{
			FString PlainMacAddress = GetMacAddress(false);
			if (PlainMacAddress.IsEmpty())
			{
				Output = FGuid::NewGuid().ToString();
			}
			else
			{
				Output = PlainMacAddress;
			}
			LocalDataStorage->SaveItem(FAccelByteUtilities::AccelByteStoredKeyDeviceId()
				, Output
				, THandler<bool>::CreateLambda([](bool bIsSuccess){})
				, FAccelByteUtilities::GetCacheFilenameGeneralPurpose());
		}
	}
	else //IF Platform-specific DeviceID available
	{
		Output = PlatformDeviceId;
	}
	
	bool bIsClientDevMode = FAccelByteUtilities::IsRunningDevMode() && !IsRunningDedicatedServer();

	if (bIsClientDevMode)
	{
		Output = FAccelByteUtilities::GetDevModeDeviceId(Output);
	}

	// append index to deviceID so each PIE instance have different deviceID
	if(InIndex > 0)
	{
		Output.Append(FString::FromInt(InIndex));
	}

	return Output;
}
