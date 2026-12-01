// Copyright (c) 2021 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.


#include "GameServerApi/AccelByteServerChallengeApi.h"
#include "Core/AccelByteHttpRetryScheduler.h"

#include "Core/AccelByteReport.h"
#include "Core/AccelByteUtilities.h"
#include "Core/AccelByteServerCredentials.h"
#include "Core/AccelByteServerSettings.h"

namespace AccelByte
{
namespace GameServerApi
{

ServerChallenge::ServerChallenge(ServerCredentials const& InCredentialsRef
	, ServerSettings const& InSettingsRef
	, FHttpRetrySchedulerBase& InHttpRef
	, TSharedPtr<FServerApiClient, ESPMode::ThreadSafe> InServerApiClient)
	: FServerApiBase(InCredentialsRef, InSettingsRef, InHttpRef, InServerApiClient)
{
}

ServerChallenge::~ServerChallenge()
{
}

FAccelByteTaskWPtr ServerChallenge::GetUserChallengeProgress(const FString& UserId
	, FString const& ChallengeCode
	, THandler<FAccelByteModelsChallengeProgressResponse> const& OnSuccess
	, FErrorHandler const& OnError
	, uint64 Offset
	, uint64 Limit
	, FString const& GoalCode
	, TArray<FString> const& Tags
	, TOptional<FDateTime> DateTime)
{
	FReport::Log(FString(__FUNCTION__));

	if (UserId.IsEmpty())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("UserId cannot be empty."));
		return nullptr;
	}

	if (ChallengeCode.IsEmpty())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("ChallengeCode cannot be empty."));
		return nullptr;
	}

	TMap<FString, FString> QueryParams{
		{ TEXT("offset"), FString::FromInt(Offset) },
		{ TEXT("limit"), FString::FromInt(Limit) },
	};

	if (!GoalCode.IsEmpty())
	{
		QueryParams.Emplace(TEXT("goalCode"), GoalCode);
	}

	FString CSVTags = FString::Join(Tags, TEXT(","));

	if (DateTime.IsSet())
	{
		//format(2006-01-02T15:04:05Z)
		FString DateTimeFormatted = DateTime.GetValue().ToIso8601();
		if (!DateTimeFormatted.IsEmpty())
		{
			QueryParams.Emplace(TEXT("dateTime"), DateTimeFormatted);
		}
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/progress/%s")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetNamespace())
		, *FGenericPlatformHttp::UrlEncode(UserId)
		, *FGenericPlatformHttp::UrlEncode(ChallengeCode));

	return HttpClient.ApiRequest(TEXT("GET"), Url, QueryParams, FString(), OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::EvaluateChallengeProgress(FAccelByteModelsChallengeServerEvaluateProgressRequest const& Request
	, FVoidHandler const& OnSuccess
	, FErrorHandler const& OnError)
{
	return EvaluateChallengeProgress(Request, FAccelByteModelsChallengeEvaluateProgressOptionalParameter{}, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::EvaluateChallengeProgress(FAccelByteModelsChallengeServerEvaluateProgressRequest const& Request
	, FAccelByteModelsChallengeEvaluateProgressOptionalParameter const& OptionalParameter
	, FVoidHandler const& OnSuccess
	, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/progress/evaluate")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace()));

	TMap<FString, FString> QueryParams;
	TArray<FString> CodesToEvaluate;
	CodesToEvaluate.Append(OptionalParameter.ChallengeCodesToEvaluate);
	CodesToEvaluate.Append(OptionalParameter.ChallengeCodesToEvalute);

	if (CodesToEvaluate.Num() > 0)
	{
		FString CommaSeparatedChallengeCode = FString::Join(CodesToEvaluate, TEXT(","));
		QueryParams.Emplace(TEXT("challengeCode"), CommaSeparatedChallengeCode);
	}

	return HttpClient.ApiRequest(TEXT("POST"), Url, QueryParams, Request, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::GetUserRewards(const FString& UserId
	, THandler<FAccelByteModelsChallengeGetRewardStatusResponse> const& OnSuccess
	, FErrorHandler const& OnError
	, EAccelByteModelsChallengeRewardStatus Status
	, EAccelByteModelsChallengeSortBy SortBy
	, uint64 Offset
	, uint64 Limit)
{
	FReport::Log(FString(__FUNCTION__));

	if (!ValidateAccelByteId(UserId, EAccelByteIdHypensRule::NO_HYPENS
			, FAccelByteIdValidator::GetUserIdInvalidMessage(UserId)
			, OnError))
	{
		return nullptr;
	}

	TMap<FString, FString> QueryParams
	{
		{ TEXT("offset"), FString::FromInt(Offset) },
		{ TEXT("limit"), FString::FromInt(Limit) },
	};

	if (SortBy != EAccelByteModelsChallengeSortBy::NONE)
	{
		QueryParams.Add(TEXT("sortBy"), FAccelByteUtilities::ConvertChallengeSortByToString(SortBy));
	}

	if (Status != EAccelByteModelsChallengeRewardStatus::NONE)
	{
		QueryParams.Add(TEXT("status"), FAccelByteUtilities::GetUEnumValueAsString(Status));
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/rewards")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(UserId));

	return HttpClient.ApiRequest(TEXT("GET"), Url, QueryParams, FString(), OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::ClaimReward( FAccelByteModelsChallengeRewardClaimUserRequest const& Request,
	THandler<TArray<FAccelByteModelsChallengeReward>> const& OnSuccess, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if (!ValidateAccelByteId(Request.UserID, EAccelByteIdHypensRule::NO_HYPENS
			, FAccelByteIdValidator::GetUserIdInvalidMessage(Request.UserID)
			, OnError))
	{
		return nullptr;
	}

	if(Request.RewardIDs.Num() < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reward IDs array cannot be empty!"));
		return nullptr;
	}

	FAccelByteModelsChallengeRewardClaimRequest ClaimRequest;
	ClaimRequest.RewardIDs = Request.RewardIDs;
	
	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/rewards/claim")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(Request.UserID));

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, Request, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::ClaimReward(FAccelByteModelsChallengeRewardClaimUserRequest const& Request
	, THandler<TArray<FAccelByteModelsChallengeReward>> const& OnSuccess
	, FCustomErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if (!FAccelByteIdValidator::IsAccelByteIdValid(Request.UserID, EAccelByteIdHypensRule::NO_HYPENS))
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), FAccelByteIdValidator::GetUserIdInvalidMessage(Request.UserID), FJsonObject{});
		return nullptr;
	}

	if (Request.RewardIDs.Num() < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reward IDs array cannot be empty!"), FJsonObject{});
		return nullptr;
	}

	FAccelByteModelsChallengeRewardClaimRequest ClaimRequest;
	ClaimRequest.RewardIDs = Request.RewardIDs;

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/rewards/claim")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(Request.UserID));

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, ClaimRequest, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::ClaimReward(TArray<FAccelByteModelsChallengeRewardClaimUserRequest> const& Request,
	THandler<TArray<FAccelByteModelsChallengeRewardClaimUserResponse>> const& OnSuccess, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if(Request.Num() < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Claim rewards request array cannot be empty!"));
		return nullptr;
	}

	for(auto const& RequestItem : Request)
	{
		if (!ValidateAccelByteId(RequestItem.UserID, EAccelByteIdHypensRule::NO_HYPENS
			, FAccelByteIdValidator::GetUserIdInvalidMessage(RequestItem.UserID)
			, OnError))
		{
			return nullptr;
		}
	}

	FString ItemsString;
	if(!FAccelByteUtilities::TArrayUStructToJsonString(Request, ItemsString))
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Claim rewards request failed, failed to serialize request to JSON!"));
		return nullptr;
	}
	
	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/rewards/claim")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace()));

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, ItemsString, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::GetFailedGrants(THandler<FAccelByteModelsChallengeListFailedGrantsResponse> const& OnSuccess
	, FErrorHandler const& OnError
	, FString const& UserId
	, FString const& ChallengeCode
	, TOptional<bool> Ambiguous
	, uint64 Offset
	, uint64 Limit)
{
	FReport::Log(FString(__FUNCTION__));

	TMap<FString, FString> QueryParams
	{
		{ TEXT("offset"), FString::Printf(TEXT("%llu"), Offset) },
		{ TEXT("limit"), FString::Printf(TEXT("%llu"), Limit) },
	};

	if (!UserId.IsEmpty())
	{
		if (!ValidateAccelByteId(UserId, EAccelByteIdHypensRule::NO_HYPENS
				, FAccelByteIdValidator::GetUserIdInvalidMessage(UserId)
				, OnError))
		{
			return nullptr;
		}
		QueryParams.Add(TEXT("userId"), UserId);
	}

	if (!ChallengeCode.IsEmpty())
	{
		QueryParams.Add(TEXT("challengeCode"), ChallengeCode);
	}

	if (Ambiguous.IsSet())
	{
		QueryParams.Add(TEXT("ambiguous"), Ambiguous.GetValue() ? TEXT("true") : TEXT("false"));
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/rewards/failed-grants")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace()));

	return HttpClient.ApiRequest(TEXT("GET"), Url, QueryParams, FString(), OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::RegrantUserRewards(FString const& UserId
	, FAccelByteModelsChallengeRegrantRewardsRequest const& Request
	, THandler<FAccelByteModelsChallengeRegrantRewardsResponse> const& OnSuccess
	, FCustomErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if (!FAccelByteIdValidator::IsAccelByteIdValid(UserId, EAccelByteIdHypensRule::NO_HYPENS))
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), FAccelByteIdValidator::GetUserIdInvalidMessage(UserId), FJsonObject{});
		return nullptr;
	}

	if (Request.RewardIds.Num() < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reward IDs array cannot be empty!"), FJsonObject{});
		return nullptr;
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/rewards/regrant")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(UserId));

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, Request, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::ResolveUserFailedGrants(FString const& UserId
	, FAccelByteModelsChallengeResolveFailedGrantsRequest const& Request
	, THandler<FAccelByteModelsChallengeResolveFailedGrantsResponse> const& OnSuccess
	, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if (!ValidateAccelByteId(UserId, EAccelByteIdHypensRule::NO_HYPENS
			, FAccelByteIdValidator::GetUserIdInvalidMessage(UserId)
			, OnError))
	{
		return nullptr;
	}

	if (Request.RewardIds.Num() < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reward IDs array cannot be empty!"));
		return nullptr;
	}

	if (Request.Reason.IsEmpty())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reason cannot be empty."));
		return nullptr;
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/rewards/resolve")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(UserId));

	return HttpClient.ApiRequest(TEXT("POST"), Url, {}, Request, OnSuccess, OnError);
}

FAccelByteTaskWPtr ServerChallenge::FixUserStreak(FString const& UserId
	, FString const& ChallengeCode
	, FAccelByteModelsChallengeFixStreakRequest const& Request
	, THandler<FAccelByteModelsChallengeFixStreakResponse> const& OnSuccess
	, FErrorHandler const& OnError)
{
	FReport::Log(FString(__FUNCTION__));

	if (!ValidateAccelByteId(UserId, EAccelByteIdHypensRule::NO_HYPENS
			, FAccelByteIdValidator::GetUserIdInvalidMessage(UserId)
			, OnError))
	{
		return nullptr;
	}

	if (ChallengeCode.IsEmpty())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("ChallengeCode cannot be empty."));
		return nullptr;
	}

	if (Request.Step < 1)
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Step must be 1 or more."));
		return nullptr;
	}

	if (Request.Reason.IsEmpty())
	{
		OnError.ExecuteIfBound(static_cast<int32>(ErrorCodes::InvalidRequest), TEXT("Reason cannot be empty."));
		return nullptr;
	}

	// Optional fields are left out so the backend applies its defaults
	const TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetNumberField(TEXT("step"), Request.Step);
	Body->SetStringField(TEXT("reason"), Request.Reason);
	Body->SetBoolField(TEXT("grantRewards"), Request.GrantRewards);
	if (Request.GrantFromStep > 0)
	{
		Body->SetNumberField(TEXT("grantFromStep"), Request.GrantFromStep);
	}
	if (Request.LastStepCycle > FDateTime{0})
	{
		Body->SetStringField(TEXT("lastStepCycle"), Request.LastStepCycle.ToString(TEXT("%Y-%m-%dT%H:%M:%SZ")));
	}

	const FString Url = FString::Printf(TEXT("%s/v1/admin/namespaces/%s/users/%s/challenges/%s/streak")
		, *ServerSettingsRef.ChallengeServerUrl
		, *FGenericPlatformHttp::UrlEncode(ServerCredentialsRef->GetClientNamespace())
		, *FGenericPlatformHttp::UrlEncode(UserId)
		, *FGenericPlatformHttp::UrlEncode(ChallengeCode));

	return HttpClient.ApiRequest(TEXT("PUT"), Url, {}, Body, OnSuccess, OnError);
}
}
}
