// Copyright (c) 2024 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#pragma once

#include "CoreMinimal.h"
#include "JsonUtilities.h"
#include "Models/AccelByteGeneralModels.h"
#include "AccelByteChallengeModels.generated.h"

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeSortBy : uint8
{
	NONE = 0,
	UPDATED_AT,
	UPDATED_AT_ASC,
	UPDATED_AT_DESC,
	CREATED_AT,
	CREATED_AT_ASC,
	CREATED_AT_DESC,
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeStatus : uint8
{
	NONE = 0,
	INIT,
	RETIRED,
	TIED,
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeRotation : uint8
{
	NONE = 0,
	DAILY,
	WEEKLY,
	MONTHLY,
	CUSTOM,
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeAssignmentRule : uint8
{
	NONE = 0,
	FIXED,
	RANDOMIZED,
	UNSCHEDULED,
	CUSTOM,
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeGoalsVisibility : uint8
{
	NONE = 0,
	SHOWALL,
	PERIODONLY,
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeMatcher : uint8
{
	NONE = 0,
	EQUAL,
	LESS_THAN,
	GREATER_THAN,
	LESS_THAN_EQUAL,
	GREATER_THAN_EQUAL
};

// How a player's days are counted. Backend values are lowercase: calendar, player.
UENUM(BlueprintType)
enum class EAccelByteModelsChallengeStartMode : uint8
{
	NONE = 0,
	// Every player follows the challenge calendar (default)
	Calendar,
	// Each player's Day 1 is their own first day
	Player,
};

// How progress through the cycles is counted. Backend values are camelCase: fixedCalendar, cumulative, streak.
UENUM(BlueprintType)
enum class EAccelByteModelsChallengeModel : uint8
{
	NONE = 0,
	// Each cycle is tied to the calendar date (default)
	FixedCalendar,
	// The Nth reward is for the Nth active cycle; a missed cycle only delays the next reward
	Cumulative,
	// One step per cycle in a row; a missed cycle starts a new run
	Streak,
};

// What happens after the last step of a cumulative or streak track. Backend values: stop, restart.
UENUM(BlueprintType)
enum class EAccelByteModelsChallengeOnTrackEnd : uint8
{
	NONE = 0,
	Stop,
	Restart,
};

// How long a recoverable streak break is held. Backend values: endOfDay, endOfCycle.
UENUM(BlueprintType)
enum class EAccelByteModelsChallengeHoldWindow : uint8
{
	NONE = 0,
	// Until the end of the UTC day of the return activity (default)
	EndOfDay,
	// Until the end of the return cycle
	EndOfCycle,
};

// State of a cycle of the player's current loop, or of a step range of a track.
UENUM(BlueprintType)
enum class EAccelByteModelsChallengeCycleState : uint8
{
	NONE = 0,
	UPCOMING,
	IN_PROGRESS,
	READY_TO_CLAIM,
	CLAIMED,
	// Can be recovered when the cycle has a cost (Cost >= 0)
	MISSED,
	// A recovery of this cycle is in flight
	RECOVERING,
	EXPIRED,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeResetConfig
{
	GENERATED_BODY()

	// Valid value are 1 to 31, default to 1 for MONTHLY rotation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ResetConfig")
	int32 ResetDate{};

	// Valid value are 1 (Monday) to 7 (Sunday), default to 1 for WEEKLY rotation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ResetConfig")
	int32 ResetDay{};

	// Format hh:mm, must be in UTC timezone, default '00:00' for all rotation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ResetConfig")
	FString ResetTime{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRecoveryCycleCost
{
	GENERATED_BODY()

	// Cycle number in the loop, starting at 1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int32 Cycle{0};

	// Cost in minor units of the recovery currency, 0 is free
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int64 Cost{0};
};

// Missed-cycle recovery config of a challenge. Fields the backend omits keep -1.
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRecoveryConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	bool Enabled{false};

	// Currency of the costs
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	FString CurrencyCode{};

	// Cost of every cycle without an override, in minor units (0 is free). -1: no default, such a cycle cannot be recovered
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int64 DefaultCost{-1};

	// Cost overrides of single cycles of the loop
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	TArray<FAccelByteModelsChallengeRecoveryCycleCost> CycleCosts{};

	// How many cycles back a player can recover (1 is the last cycle only). -1: the whole current loop
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int32 LookBack{-1};

	// Free recoveries per player per UTC month. -1: unlimited
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int32 FreePerMonth{-1};

	// Paid recoveries per player per UTC month. -1: unlimited
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int32 PaidPerMonth{-1};

	// Recoveries per player per UTC day. -1: unlimited
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	int32 MaxPerDay{-1};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallenge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString Code{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString Name{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString Description{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeStatus Status{EAccelByteModelsChallengeStatus::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString CreatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString UpdatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString StartDate{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString EndDate{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	int64 ActiveGoalsPerRotation{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeRotation Rotation{EAccelByteModelsChallengeRotation::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeAssignmentRule AssignmentRule{EAccelByteModelsChallengeAssignmentRule::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeGoalsVisibility GoalsVisibility{EAccelByteModelsChallengeGoalsVisibility::NONE};

	// Describe number of period challenge will be retired after.
	// The unit depends on rotation type. If rotation is DAILY the unit is in days, MONTHLY the unit is in months etc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	int32 EndAfter{0};

	// Describe number of period challenge's goals will be repeated after.
	// The unit depends on rotation type. If rotation is DAILY the unit is in days, MONTHLY the unit is in months etc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	int32 RepeatAfter{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FAccelByteModelsChallengeResetConfig ResetConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeStartMode StartMode{EAccelByteModelsChallengeStartMode::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeModel Model{EAccelByteModelsChallengeModel::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeOnTrackEnd OnTrackEnd{EAccelByteModelsChallengeOnTrackEnd::NONE};

	// Present only for the streak model
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	EAccelByteModelsChallengeHoldWindow HoldWindow{EAccelByteModelsChallengeHoldWindow::NONE};

	// Missed-cycle recovery config in force; Enabled is false when the challenge has none
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FAccelByteModelsChallengeRecoveryConfig Recovery{};

	// Whether the rewards of a completed goal are granted without a claim call
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	bool AutoClaim{false};

	// When AutoClaim was last turned on; empty when never on
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FString AutoClaimEnabledAt{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsGetChallengesResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	TArray<FAccelByteModelsChallenge> Data{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges")
	FAccelByteModelsPaging Paging{};
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeGoalRequirementPredicateParameterType : uint8
{
	NONE = 0,
	STATISTIC,
	ENTITLEMENT,
	ACHIEVEMENT,
	USERACCOUNT,
	STATISTIC_CYCLE,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalRequirementPredicate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	EAccelByteModelsChallengeGoalRequirementPredicateParameterType ParameterType{EAccelByteModelsChallengeGoalRequirementPredicateParameterType::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString ParameterName{};

	// EQUAL, LESS_THAN, GREATER_THAN, LESS_THAN_EQUAL, GREATER_THAN_EQUAL
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Matcher{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	float TargetValue{0.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString StatCycleId{};
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeGoalRequirementOperator : uint8
{
	NONE = 0,
	AND,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	EAccelByteModelsChallengeGoalRequirementOperator Operator{EAccelByteModelsChallengeGoalRequirementOperator::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FAccelByteModelsChallengeGoalRequirementPredicate> Predicates{};
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeRewardType : uint8
{
	NONE = 0,
	STATISTIC,
	ENTITLEMENT,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	float Qty{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ItemId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ItemName{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	EAccelByteModelsChallengeRewardType Type{EAccelByteModelsChallengeRewardType::NONE};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeSchedule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedule")
	FDateTime EndTime{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedule")
	int32 Order{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedule")
	FDateTime StartTime{0};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Code{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString ChallengeCode{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Namespace{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Name{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Description{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString CreatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString UpdatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	bool IsActive{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FString> Tags{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FAccelByteModelsChallengeGoalRequirement> RequirementGroups{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FAccelByteModelsChallengeGoalReward> Rewards{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FAccelByteModelsChallengeSchedule Schedule{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Code{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString ChallengeCode{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Namespace{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Name{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString Description{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString CreatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	FString UpdatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	bool IsActive{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FString> Tags{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FAccelByteModelsChallengeGoalRequirement> RequirementGroups{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Goals")
	TArray<FAccelByteModelsChallengeGoalReward> Rewards{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalMeta
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	int32 ActiveGoalsPerRotation{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	EAccelByteModelsChallengeAssignmentRule AssignmentRule{EAccelByteModelsChallengeAssignmentRule::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FString Code{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FDateTime CreatedAt{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FString Description{};

	// Describe number of period challenge will be retired after.
	// The unit depends on rotation type. If rotation is DAILY the unit is in days, MONTHLY the unit is in months etc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	int32 EndAfter{0}; 

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FDateTime EndDate{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	EAccelByteModelsChallengeGoalsVisibility GoalsVisibility{EAccelByteModelsChallengeGoalsVisibility::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FString Name{};	

	// Describe number of period challenge's goals will be repeated after.
	// The unit depends on rotation type. If rotation is DAILY the unit is in days, MONTHLY the unit is in months etc.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	int32 RepeatAfter{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FAccelByteModelsChallengeResetConfig ResetConfig{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	EAccelByteModelsChallengeRotation Rotation{EAccelByteModelsChallengeRotation::NONE}; 

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FDateTime StartDate{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	EAccelByteModelsChallengeStatus Status{EAccelByteModelsChallengeStatus::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | GoalMeta")
	FDateTime UpdatedAt{0};
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeRewardStatus : uint8
{
	NONE = 0,
	UNCLAIMED,
	CLAIMED,
	// A grant failed and is still owed; claim again to retry
	GRANT_FAILED,
	// A failed grant an admin resolved without granting it; not owed
	VOIDED,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString Id{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ChallengeCode{};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString GoalCode{};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString GoalProgressionId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	EAccelByteModelsChallengeRewardStatus Status{EAccelByteModelsChallengeRewardStatus::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString UserId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	float Qty{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ItemId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ItemName{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	EAccelByteModelsChallengeRewardType Type{EAccelByteModelsChallengeRewardType::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString CreatedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString UpdatedAt{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGetRewardStatusResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	TArray<FAccelByteModelsChallengeReward> Data{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FAccelByteModelsPaging Paging{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRewardClaimRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	TArray<FString> RewardIDs{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRewardClaimUserRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	TArray<FString> RewardIDs{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString UserID{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeError
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Error")
	FJsonObjectWrapper Attributes{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Error")
	int32 ErrorCode{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Error")
	FString ErrorMessage{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Error")
	FString Message{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Error")
	FString Name{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRewardClaimUserResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FAccelByteModelsChallengeError ErrorDetail{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	bool IsSuccess{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FAccelByteModelsChallengeReward Rewards{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString UserID{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalProgressRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString Id{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString CompletedAt{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	float TargetValue{0.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	float CurrentValue{0.0f};

	// EQUAL, LESS_THAN, GREATER_THAN, LESS_THAN_EQUAL, GREATER_THAN_EQUAL
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString Matcher{};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString ParameterName{};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString ParameterType{}; 
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString StatCycleId{};
};

UENUM(BlueprintType)
enum class EAccelByteModelsChallengeGoalProgressStatus : uint8
{
	NONE = 0,
	ACTIVE,
	COMPLETED,
	RETIRED,
	NOT_STARTED,
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeClaimableUserReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	FString GoalProgressionId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	FString Id{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	FString ItemId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	FString ItemName{};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	int32 Qty{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	EAccelByteModelsChallengeRewardStatus Status{ EAccelByteModelsChallengeRewardStatus::NONE };
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | ClaimableUserReward")
	EAccelByteModelsChallengeRewardType Type{ EAccelByteModelsChallengeRewardType::NONE };
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeGoalProgress
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString ChallengeCode{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FDateTime CompletedAt{ 0 };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsChallengeGoal Goal{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString GoalCode{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString GoalProgressionId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	TArray<FAccelByteModelsChallengeGoalProgressRequirement> RequirementProgressions{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	EAccelByteModelsChallengeGoalProgressStatus Status{EAccelByteModelsChallengeGoalProgressStatus::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	TArray<FAccelByteModelsChallengeClaimableUserReward> ToClaimRewards{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeProgressMetaPeriod
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress ")
	FDateTime StartTime{ 0 };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress ")
	FDateTime EndTime{ 0 };
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeProgressMeta
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString Code{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString Name{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString Description{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString StartDate{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString EndDate{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FString UserId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsChallengeProgressMetaPeriod Period{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeCycleStateInfo
{
	GENERATED_BODY()

	// Cycle number in the loop, starting at 1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Cycle")
	int32 Cycle{0};

	// Start of the cycle; pass it to RecoverCycle to recover a MISSED cycle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Cycle")
	FDateTime CycleStart{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Cycle")
	EAccelByteModelsChallengeCycleState State{EAccelByteModelsChallengeCycleState::NONE};

	// Cost of recovering a MISSED cycle in minor units of the recovery currency (0 is free). -1: not recoverable
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Cycle")
	int64 Cost{-1};
};

// What the player can recover now. Counters the backend omits keep -1 (unlimited).
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRecoveryStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Recovery")
	bool Enabled{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Recovery")
	FString CurrencyCode{};

	// Free recoveries left this UTC month
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Recovery")
	int32 FreeRemaining{-1};

	// Paid recoveries left this UTC month
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Recovery")
	int32 PaidRemaining{-1};

	// Recoveries left today (UTC)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Recovery")
	int32 PerDayRemaining{-1};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeTrackStateRange
{
	GENERATED_BODY()

	// First step of the range
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 From{0};

	// Last step of the range
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 To{0};

	// CLAIMED, READY_TO_CLAIM, IN_PROGRESS or UPCOMING
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	EAccelByteModelsChallengeCycleState State{EAccelByteModelsChallengeCycleState::NONE};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRecoverableCycle
{
	GENERATED_BODY()

	// Start of the missed cycle; pass it to RecoverCycle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	FDateTime CycleStart{0};

	// Cost in minor units of the recovery currency (0 is free)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int64 Cost{0};

	// MISSED or RECOVERING
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	EAccelByteModelsChallengeCycleState State{EAccelByteModelsChallengeCycleState::NONE};
};

// A streak break held until the missed cycles are recovered, the player restarts, or HoldUntil passes.
// No break is held when RecoverableCycles is empty.
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengePendingBreak
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	FDateTime HoldUntil{0};

	// Missed cycles still to recover, oldest first
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	TArray<FAccelByteModelsChallengeRecoverableCycle> RecoverableCycles{};
};

// The run before the current one, while one of its steps still has a reward to claim. Run is 0 when absent.
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengePreviousRun
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 Run{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	TArray<FAccelByteModelsChallengeTrackStateRange> States{};
};

// The player's place on the track of a cumulative or streak challenge. Model is NONE for other challenges.
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeTrack
{
	GENERATED_BODY()

	// Cumulative or Streak
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	EAccelByteModelsChallengeModel Model{EAccelByteModelsChallengeModel::NONE};

	// Run of the player, starting at 1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 Run{0};

	// Steps done in the run
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 Step{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 TotalSteps{0};

	// The step the next active cycle gives, 0 when the run is complete
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 NextStep{0};

	// Whether the player already took a step in the current cycle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	bool AdvancedThisCycle{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	bool RunComplete{false};

	// State of the steps of the run, as ranges
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	TArray<FAccelByteModelsChallengeTrackStateRange> States{};

	// Streak only: consecutive cycles counted; 0 once a cycle was missed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	int32 Streak{0};

	// Streak only: whether the streak resets if the current cycle ends without a step
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	bool StreakAtRisk{false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	FAccelByteModelsChallengePendingBreak PendingBreak{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress | Track")
	FAccelByteModelsChallengePreviousRun PreviousRun{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeProgressResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	TArray<FAccelByteModelsChallengeGoalProgress> Data{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsChallengeProgressMeta Meta{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsPaging Paging{};

	// State of every cycle of the player's current loop (fixed calendar challenges with per-player start)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	TArray<FAccelByteModelsChallengeCycleStateInfo> Cycles{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsChallengeRecoveryStatus Recovery{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Progress")
	FAccelByteModelsChallengeTrack Track{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeServerEvaluateProgressRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Server | Progress")
	TArray<FString> UserIds{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeEvaluateProgressOptionalParameter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Server | Progress | Optional")
	TArray<FString> ChallengeCodesToEvaluate{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Server | Progress | Optional", Meta=(DeprecatedProperty, DeprecationMessage="Use ChallengeCodesToEvaluate instead."))
	TArray<FString> ChallengeCodesToEvalute{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsScheduleByGoalResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FDateTime StartTime{0};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FDateTime EndTime{0};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsScheduleResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FDateTime StartTime{0};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FDateTime EndTime{0};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	TArray<FAccelByteModelsChallengeGoalResponse> Goals{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeListSchedulesResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	TArray<FAccelByteModelsScheduleResponse> Data{};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FAccelByteModelsPaging Paging{};

};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeListScheduleByGoalResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	TArray<FAccelByteModelsScheduleByGoalResponse> Data{};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Schedules")
	FAccelByteModelsPaging Paging{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRecoverCycleResponse
{
	GENERATED_BODY()

	// Rewards of the recovered cycle, granted at once
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Recovery")
	TArray<FAccelByteModelsChallengeReward> Rewards{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeStreakRestartResponse
{
	GENERATED_BODY()

	// Run of the player after the restart
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Streak")
	int32 Run{0};

	// Steps done in the run (1: the held cycle is Day 1 of the new run)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Streak")
	int32 Step{0};

	// Start of the cycle of the latest step
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Streak")
	FDateTime LastStepCycle{0};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeFailedClaimReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString Id{};

	// ITEM_NOT_FOUND, INVALID_ITEM, PLATFORM_ERROR, STATISTIC_ERROR or GRANT_IN_PROGRESS (retry later).
	// A regrant of a reward that is not GRANT_FAILED gives NOT_REGRANTABLE.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString Reason{};
};

// Error body of a claim or an admin regrant that did not grant every reward (HTTP 422).
// Convert the FJsonObject of the FCustomErrorHandler overloads of ClaimReward and of
// ServerChallenge::RegrantUserRewards into this struct.
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengePartialClaimError
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	int32 ErrorCode{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	FString ErrorMessage{};

	// Rewards granted by this call
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	TArray<FAccelByteModelsChallengeReward> Granted{};

	// Rewards not granted, each with a stable reason code
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Rewards")
	TArray<FAccelByteModelsChallengeFailedClaimReward> Failed{};
};

// A reward whose grant failed and is still owed
USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeFailedGrant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString Id{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString UserId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString ChallengeCode{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString GoalCode{};

	// Always GRANT_FAILED in this list
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	EAccelByteModelsChallengeRewardStatus Status{EAccelByteModelsChallengeRewardStatus::NONE};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	EAccelByteModelsChallengeRewardType Type{EAccelByteModelsChallengeRewardType::NONE};

	// Item SKU (entitlement) or stat code (statistic)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString ItemId{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	float Qty{0.0f};

	// ITEM_NOT_FOUND, INVALID_ITEM, PLATFORM_ERROR or STATISTIC_ERROR
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString FailureReason{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString LastError{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	int32 Attempts{0};

	// Next automatic retry (RFC 3339), empty for a permanent failure
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString NextRetryAt{};

	// A statistic grant that was sent with an unknown outcome; regrant it only with ConfirmAmbiguous
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	bool Ambiguous{false};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeListFailedGrantsResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FAccelByteModelsChallengeFailedGrant> Data{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FAccelByteModelsPaging Paging{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRegrantRewardsRequest
{
	GENERATED_BODY()

	// GRANT_FAILED rewards of the user, at most 100
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FString> RewardIds{};

	// Must be true to send an ambiguous statistic grant again; the update may then be applied twice
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	bool ConfirmAmbiguous{false};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeRegrantRewardsResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FAccelByteModelsChallengeReward> Granted{};

	// Always empty on success; a regrant that failed for any reward ends in the error delegate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FAccelByteModelsChallengeFailedClaimReward> Failed{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeResolveFailedGrantsRequest
{
	GENERATED_BODY()

	// GRANT_FAILED rewards of the user, at most 100
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FString> RewardIds{};

	// Why the rewards are not granted, for the audit log; required, at most 500 characters
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString Reason{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeResolveSkippedReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString Id{};

	// NOT_FOUND, NOT_GRANT_FAILED, ALREADY_VOIDED or GRANT_IN_PROGRESS (try again later)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString Reason{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeResolveFailedGrantsResponse
{
	GENERATED_BODY()

	// Rewards set to VOIDED by this call
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FString> Resolved{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FAccelByteModelsChallengeResolveSkippedReward> NotResolved{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeFixStreakRequest
{
	GENERATED_BODY()

	// Steps of the current run after the fix, 1 to the number of goals; must differ from the current step
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	int32 Step{0};

	// Why the streak is fixed, for the audit log; required, at most 500 characters
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString Reason{};

	// Complete and pay the steps above the current one up to Step; a step paid before is never paid again
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	bool GrantRewards{false};

	// First step to pay with GrantRewards; 0 for the step above the current one
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	int32 GrantFromStep{0};

	// Start of the cycle of the latest step after the fix (UTC); 0 for the backend default
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FDateTime LastStepCycle{0};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeStreakState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	int32 Run{0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	int32 Step{0};

	// Start of the cycle of the latest step (RFC 3339), empty before the first step
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FString LastStepCycle{};
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsChallengeFixStreakResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FAccelByteModelsChallengeStreakState Before{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	FAccelByteModelsChallengeStreakState After{};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FString> GrantedRewardIds{};

	// Rewards of the paid steps that are still owed; the grant worker, a claim or a regrant finishes them
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AccelByte | Category | Models | Challenges | Support")
	TArray<FString> NotGrantedRewardIds{};
};