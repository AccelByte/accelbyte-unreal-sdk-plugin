// Copyright (c) 2020-2022 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#pragma once

#include "Core/AccelByteError.h"
#include "Core/AccelByteIdValidator.h"
#include "JsonObjectConverter.h"
#include "Models/AccelByteEcommerceModels.h"
#include "Math/NumericLimits.h"
#include "Models/AccelByteChallengeModels.h"
#include "openssl/sha.h"
#include "AccelByteUtilities.generated.h"

// AccelByte IDs have a max length of 32, as they are UUIDs that are striped of their hyphens
#define ACCELBYTE_ID_LENGTH 32
#define ACCELBYTE_ID_LENGTH_WITH_HYPENS 36

using AccelByte::THandler;
using AccelByte::FErrorHandler;

static constexpr int32 UserIdsURLLimit = 40;

static constexpr int32 MaximumQueryLimit = 100;
static constexpr int32 MaximumEntitlementIds = 20;

#if !PLATFORM_SWITCH
static constexpr size_t ShaDigestLength = SHA_DIGEST_LENGTH;
#else
static constexpr size_t ShaDigestLength = 20;
#endif

enum class EAccelBytePlatformType : uint8;
enum class EAccelByteDevModeDeviceIdMethod : uint8;
enum class EJwtResult
{
	Ok,
	MalformedJwt,
	SignatureMismatch,
	AlgorithmMismatch,
	MalformedPublicKey
};

UENUM(BlueprintType)
enum class EAccelByteDevModeDeviceIdMethod : uint8
{
	UNSPECIFIED = 0,
	COMMANDLINE = 1,
	PICK_RANDOM = 2,
	RANDOMIZE = 3,
	PERSISTENT = 4
};

/**
 * @brief RSA public key with parameters encoded in Base64Url. Only supports 2048 bits modulus and 24 bits exponent.
 */
class ACCELBYTEUE4SDK_API FRsaPublicKey
{
public:
	
	/**
	 * @brief Construct FRsaPublicKey with modulus and exponent.
	 * 
	 * @param ModulusB64Url RSA modulus (n) in Base64URL format.
	 * @param ExponentB64Url RSA exponent (e) in Base64URL format.
	 */
	FRsaPublicKey(FString ModulusB64Url, FString ExponentB64Url); 

	/**
	 * @brief Check if this RSA public key is valid.
	 *
	 * @return Valid RSA Public key or not.
	 */
	bool IsValid() const;

	
	/**
	 * @brief Convert RSA public key to armored PEM format.
	 * 
	 * @return PEM format armored with "-----BEGIN PUBLIC KEY-----" and "-----END PUBLIC KEY-----"
	 */
	FString ToPem() const;

private:
	FString const ModulusB64Url;
	FString const ExponentB64Url;
};


/**
 * @brief Provide access to verify JWT and extract its content.
 */
class ACCELBYTEUE4SDK_API FJwt
{
public:
	/**
	 * @brief Construct FJwt from JWT string.
	 * 
	 * @param JwtString JWT encoded as dot separated Base64Url string.
	 */
	explicit FJwt(FString JwtString);

	/**
	 * @brief Verify this JWT using RSA public key.
	 * 
	 * @param Key RSA public key.
	 * 
	 * @return EJwtResult::Ok if signature match.
	 */
	EJwtResult VerifyWith(FRsaPublicKey Key) const;

	/**
	 * @brief Get header content from JWT. Content could be any valid JSON having at least "alg" field.
	 * 
	 * @return JWT header.
	 */
	TSharedPtr<FJsonObject> const& Header() const;

	/**
	 * @brief Get payload content from JWT. Content could be any valid JSON.
	 * 
	 * @return JWT payload.
	 */
	TSharedPtr<FJsonObject> const& Payload() const;

	/**
	 * @brief Check if this JWT format is correct and both and payload are valid JSON encoded as Base64URL.
	 * 
	 * @return true if  this JWT is valid, and
	 * @return false if otherwise.
	 */
	bool IsValid() const;

private:
	FString const JwtString;
	int32 const HeaderEnd;
	int32 const PayloadEnd;
	TSharedPtr<FJsonObject> const HeaderJsonPtr;
	TSharedPtr<FJsonObject> const PayloadJsonPtr;
};

/**
 * Enum used to determine whether the server management from this instance
 */
enum class EAccelByteCurrentServerManagementType
{
	NOT_A_SERVER,
	LOCAL_SERVER,
	ONLINE_ARMADA,
	ONLINE_AMS
};

class ACCELBYTEUE4SDK_API FAccelByteUtilities
{
public:	
	static constexpr uint8 FieldRemovalFlagObjects = 1 << 0;
	static constexpr uint8 FieldRemovalFlagArrays  = 1 << 1;
	static constexpr uint8 FieldRemovalFlagStrings = 1 << 2;
	static constexpr uint8 FieldRemovalFlagDates   = 1 << 3;
	static constexpr uint8 FieldRemovalFlagNumbers = 1 << 4;
	static constexpr uint8 FieldRemovalFlagNull    = 1 << 5;
	static constexpr uint8 FieldRemovalFlagNested  = 1 << 6;
	static constexpr uint8 FieldRemovalFlagNumbersZeroValues = 1 << 7;
	static constexpr uint8 FieldRemovalFlagAll     = 0xFF & ~FieldRemovalFlagNumbersZeroValues;

#if (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 4)
	static TMap<FName, FString> JsonKeyToActualValue;
#endif
	
	static bool IsRunningDevMode();
	
	//Obsolete the general purpose file cache file
	static FString AccelByteStorageFile();
	//Filename to cache CriticalEvent telemetries
	static FString GetCacheFilenameTelemetry();
	//Filename to cache cache (DeviceID & refresh token)
	static FString GetCacheFilenameGeneralPurpose();

	template<typename CharType = TCHAR, template<typename> class PrintPolicy = TPrettyJsonPrintPolicy, typename InStructType>
	static bool TArrayUStructToJsonString(TArray<InStructType> const& InArray
		, FString& OutJsonString
		, int64 CheckFlags = 0
		, int64 SkipFlags = 0
		, int32 Indent = 0)
	{
		const UStruct* StructDefinition = InStructType::StaticStruct();
		TArray< TSharedPtr<FJsonValue> > JsonArray;

		for (auto& Item : InArray)
		{
			const void* Struct = &Item;
			TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject());
			if (FJsonObjectConverter::UStructToJsonObject(StructDefinition, Struct, JsonObject.ToSharedRef(), CheckFlags, SkipFlags, nullptr))
			{
				TSharedRef< FJsonValueObject > JsonValue = MakeShareable(new FJsonValueObject(JsonObject));
				JsonArray.Add(JsonValue);
			}
		}

		TSharedRef<TJsonWriter<CharType, PrintPolicy<CharType>>> JsonWriter = TJsonWriterFactory<CharType, PrintPolicy<CharType>>::Create(&OutJsonString, Indent);
		if (FJsonSerializer::Serialize(JsonArray, JsonWriter))
		{
			JsonWriter->Close();
			return true;
		}
		else
		{
			UE_LOG(LogJson, Warning, TEXT("UStructToFormattedObjectString - Unable to write out json"));
			JsonWriter->Close();
		}

		return false;
	}

	static void RemoveEmptyStrings(TSharedPtr<FJsonObject> Json);

	/**
	 * @brief Shallow copy of a JSON object that owns its own key storage.
	 * From UE 5.8 a copy-constructed FJsonObject shares an unlocked key set with its source,
	 * so adding fields to copies of one object from different threads corrupts it.
	 */
	static FJsonObject CopyJsonObject(FJsonObject const& Source);

#if (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 4)

	// Remove all matchin key value if it identical with the value
	static void RemoveMatchingKeyValuePairs();

	// Convert a Json object key with the actual expectation value
	static void FixupAllJsonKeys(TSharedPtr<FJsonObject>& JsonObject, const TMap<FName, FString>& JsonKeyToExpectedValue);
#endif
	
	/**
	 * @brief Convert an UEnum value into a String enum value.
	 *
	 * @param Value UEnum value.
	 * 
	 * @return String value of specified UEnum. 
	 */
	template<typename TEnum>
	static FString GetUEnumValueAsString(TEnum Value)
	{
		FString ValueString = UEnum::GetValueAsString(Value);
		FString Delimiter = TEXT("::");

		TArray<FString> ParsedStrings;

		ValueString.ParseIntoArray(ParsedStrings, *Delimiter);

		return ParsedStrings.Last();
	}

	/**
	 * @brief Convert a String enum value into a UEnum value.
	 *
	 * @param ValueString String enum value.
	 *
	 * @return UEnum value of specified String enum.
	 */
	template<typename TEnum>
	static TEnum GetUEnumValueFromString(FString const& ValueString)
	{
		UEnum* EnumPtr = StaticEnum<TEnum>();
		int64 ValueInt = 0;

		if (EnumPtr != nullptr)
		{
			ValueInt = EnumPtr->GetValueByNameString(ValueString);

			if (ValueInt == INDEX_NONE)
			{
				ValueInt = 0;
			}
		}

		return static_cast<TEnum>(ValueInt);
	}

	/**
	 * @brief Retrieve Platform name from the specified PlatformType.
	 *
	 * @param Platform Platform type enumeration.
	 */
	static FString GetPlatformString(EAccelBytePlatformType Platform);

	static FString GetAuthenticatorString(EAccelByteLoginAuthFactorType Authenticator);
	
	static FString CreateQueryParams(TMap<FString, FString> Map
		, FString SuffixChar = TEXT("?"));
 
	static FString CreateQueryParamValueUrlEncodedFromArray(TArray<FString> const& Array
		, FString const& Delimiter = TEXT(","));
	
	/**
	 * @brief Remove fields which have empty values according to the given flags. Defaults to removing empty objects/arrays, blank
	 * strings, and looping recursively on object and array field values.
	 * Possible Removal flags are as follow:
	 *	 - FieldRemovalFlagObjects: for empty JSON object value
	 *	 - FieldRemovalFlagArrays: for empty JSON array value
	 *	 - FieldRemovalFlagStrings: for empty string value
	 *	 - FieldRemovalFlagDates: for empty date value
	 *	 - FieldRemovalFlagNumbers: for empty number value
	 *	 - FieldRemovalFlagNull: for null value
	 *	 - FieldRemovalFlagNested: for empty nested value
	 *
	 * @param JsonObjectPtr JSON object which will be modified.
	 * @param Flags Removal flags for the empty value using bit flag.
	 * @param ExcludedFieldNames Specified field names that will be excluded in the omission process.
	 */
	static void RemoveEmptyFieldsFromJson(TSharedPtr<FJsonObject> const& JsonObjectPtr
		, uint8 const Flags = FieldRemovalFlagObjects | FieldRemovalFlagStrings | FieldRemovalFlagArrays | FieldRemovalFlagNested
		, TArray<FString> const& ExcludedFieldNames = {});

	/**
	 * @brief Convert array of UStructs into JSON array string.
	 *
	 * @param Objects List of UStruct objects.
	 * @param OutString Output string.
	 */
	template<typename ObjectType> 
	static bool UStructArrayToJsonObjectString(TArray<ObjectType> const& Objects
		, FString& OutString)
	{
		OutString.Append(TEXT("["));	
		FString JsonArrayString = TEXT("");
		for (auto& Item : Objects)
		{
			FString Delimiter =	JsonArrayString.IsEmpty() ? TEXT("") : TEXT(",");
			JsonArrayString.Append(Delimiter);
			FString JsonObjectString = TEXT("");
			if (!FJsonObjectConverter::UStructToJsonObjectString(Item, JsonObjectString))
			{
				return false;
			}
			JsonArrayString.Append(JsonObjectString); 
		}
		OutString.Append(JsonArrayString);
		OutString.Append(TEXT("]")); 
		return true;
	}
	/**
	 * @brief Convert array of UStructs into JSON array string, omitting fields left empty.
	 *
	 * Behaves like UStructArrayToJsonObjectString, except each element drops its empty strings, arrays and
	 * objects, so optional fields the caller never set are absent from the payload instead of being sent as
	 * empty values. Zero valued numbers are preserved, so a required numeric field set to 0 still reaches the
	 * server. Returns false if any element fails to serialize, in which case OutString is not usable.
	 *
	 * @param Objects List of UStruct objects.
	 * @param OutString Output string.
	 */
	template<typename ObjectType>
	static bool UStructArrayToJsonObjectStringOmitEmptyFields(TArray<ObjectType> const& Objects
		, FString& OutString)
	{
		TArray<TSharedPtr<FJsonValue>> JsonArray;
		JsonArray.Reserve(Objects.Num());
		for (ObjectType const& Item : Objects)
		{
			TSharedPtr<FJsonObject> JsonObject = FJsonObjectConverter::UStructToJsonObject(Item);
			if (!JsonObject.IsValid())
			{
				return false;
			}
			// Flags are passed explicitly rather than relying on RemoveEmptyFieldsFromJson's defaults, so a
			// change to those defaults cannot silently alter what this serializer omits.
			RemoveEmptyFieldsFromJson(JsonObject
				, FieldRemovalFlagObjects | FieldRemovalFlagStrings | FieldRemovalFlagArrays | FieldRemovalFlagNested);
			JsonArray.Add(MakeShared<FJsonValueObject>(JsonObject));
		}

		OutString.Reset();
		TSharedRef<TJsonWriter<>> const Writer = TJsonWriterFactory<>::Create(&OutString);
		return FJsonSerializer::Serialize(JsonArray, Writer);
	}

	/**
	 * @brief Generate a new team Id for player session.
	 * 
	 * @return String of team id with UUID format.
	 */
	static FString GenerateSessionTeamId();

	/**
	 * @brief Encode HMAC the message using built in function from UnrealEngine and then Base64 the result.
	 * 
	 * @param Message Specified text.
	 * @param Key HMAC Buffer Key.
	 * 
	 * @return Encoded string result.
	 */
	static FString EncodeHMACBase64(FString const& Message
		, FString const& Key);

	/**
	 * @brief Get current Platform name.
	 *
	 * @return Current Platform name.
	 */
	static FString GetPlatformName();

	/**
	 * @brief Execute XOR operation between two string values.
	 *
	 * @param Input Specified input string.
	 * @param Key Specified key string.
	 * 
	 * @return String result from XOR operation.
	 */
	static FString XOR(FString const& Input
		, FString const& Key);

	/**
	 * @brief Retrieve AuthTrustId that was cached in a filed.
	 *
	 * @return AuthTrustId string.
	 */
	static FString GetAuthTrustId();

	/**
	 * @brief Store AuthTrustId value to a file.
	 *
	 * @param AuthTrustId AuthTrustId.
	 */
	static void SetAuthTrustId(FString const& AuthTrustId);

	/**
	 * @brief Retrieve Authorization Code provided by AccelByte Launcher. 
	 *
	 * @return Authorization code either from command line argument or environment variable.
	 */
	static FString GetAuthorizationCode();

	/**
	 * @brief Retrieve an information if get authorization code is using exchange method provided by AccelByte Launcher. 
	 *
	 * @return Whether the current exchange method using exchange code or authorization code from command line argument.
	 */
	static bool IsUsingExchangeCode();

	/**
	 * @brief Get game client flight id.
	 *
	 * @return Flight id of game client.
	 */
	static FString GetFlightId();

	/**
	 * @brief Get the key to DeviceID cache entry
	 */
	static FString AccelByteStoredKeyDeviceId() { return FString(TEXT("DeviceId")); }

	/**
	 * @brief Parse command line to obtain an argument that:
	 *  * intialized by dash (-)
	 *  * contain a value that following equal sign (=)
	 *  Assuming the switch is case insesitive
	 *  Example: -serverip=127.0.0.1
	 *     key or switch is the serverip
	 *     value is 127.0.0.1
	 *     
	 *  @param Key The key of switch argument.
	 *  @param Value The operation result will be returned through this parameter.
	 * 
	 *  @return True if value from the second parameter is returned and
	 *  @return False if no value/args can be found
	 */
	static bool GetValueFromCommandLineSwitch(const FString& Key, FString& Value);
	static bool GetValueFromCommandLineSwitch(const FString& Key, int& Value);
	static bool GetValueFromCommandLineSwitch(const FString& Key, bool& Value);
	static bool GetAccelByteConfigFromCommandLineSwitch(const FString& Key, FString& Value);
	static bool GetAccelByteConfigFromCommandLineSwitch(const FString& Key, int& Value);
	static bool GetAccelByteConfigFromCommandLineSwitch(const FString& Key, bool& Value);
	static bool LoadABConfigFallback(const FString& Section, const FString& Key, FString& Value, const FString& DefaultSection = TEXT(""));
	static bool LoadABConfigFallback(const FString& Section, const FString& Key, bool& Value, const FString& DefaultSection = TEXT(""));
	static bool LoadABConfigFallback(const FString& Section, const FString& Key, int& Value, const FString& DefaultSection = TEXT(""));
	static FString ConvertItemSortByToString(EAccelByteItemListSortBy const& SortBy);
	static FString ConvertChallengeSortByToString(EAccelByteModelsChallengeSortBy const& SortBy);
	static bool ReplaceDecimalSeparator(FString& NumberStr, const TCHAR* From, const TCHAR* To);
	static bool IsNumericString(const FString& String);
	static bool IsLanguageUseCommaDecimalSeparator();
	static bool IsAccelByteIDValid(FString const& AccelByteId, EAccelByteIdHypensRule HypenRule = EAccelByteIdHypensRule::NO_RULE);
	static void AppendModulesVersionToMap(TMap<FString, FString>& Headers);
	static FString GetContentType(EAccelByteFileType const& FileType);
	static const FString GenerateHashString(const FString& Message);
	static bool IsValidEmail(const FString& Email);

	/**
	 * Split an array into multiple arrays with a maximum element number.
	 * @param InArray Array to split.
	 * @param Num Number of maximum elements per array.
	 * @param OutArrays Result with array split with maximum element number.
	 */
	static bool SplitArraysToNum(const TArray<FString>& InArray, const int32 Num, TArray<TArray<FString>>& OutArrays);

	/**
	 * @brief Convert an AccelByte general sort enum into a string value.
	 *
	 * @param SortBy The AccelByte enum value to be converted.
	 *
	 * @return The string representation of the given enum value.
	 */
	static FString ConvertAccelByteGeneralSortByToString(EAccelByteGeneralSortBy SortBy);

	/**
	 * @brief Obtain DeviceID for development mode
	 * GAME CLIENT NON SHIPPING BUILD ONLY!
	 * Can be controlled using either command-line args or configuration file.
	 * 
	 * IF you want to FORCEFULLY override the device ID:
	 * 	Please use Command-line args.
	 * 	Example:
	 * 	"PackagedGameClient.exe -deviceid YOUR_DEVICE_ID ......"
	 * 
	 * ELSE use the "DefaultEngine.ini" file to control the device ID.
	 * First of all, select the override method using this field in configuration:
	 * ===>Section:	[AccelByte.Dev]
	 * 	Key:		DeviceIdOverrideMethod=(STRING)
	 * 	Value:
	 * 	Supported string as enumerator = {COMMANDLINE, PICK_RANDOM, RANDOMIZE, PERSISTENT}
	 * 	Example
	 * 			[AccelByte.Dev]
	 * 			DeviceIdOverrideMethod=RANDOMIZE
	 * 	IF this field is wrong or left empty:
	 * 		The override behavior will be done by the following method order [COMMANDLINE, PICK_RANDOM, RANDOMIZE, PERSISTENT]
	 * 
	 * Then specify the key/value for the list of PICK_RANDOM override method
	 * ===>Section:	[AccelByte.Dev]
	 * 	Key:
	 * 		[_] DeviceId=(STRING[])
	 * 			Example
	 * 				[AccelByte.Dev]
	 * 				+DeviceId=aaasdfsadfasd
	 * 				+DeviceId=sdahssdghsgfd
	 * 				+DeviceId=safvcgdsfgsgf
	 * 				+DeviceId=gsdgdsfgfafsf
	 * 
	 * COMPILED EXAMPLE from DefaultEngine.ini
	 * [AccelByte.Dev]
	 * DeviceIdOverrideMethod=[COMMANDLINE, or PICK_RANDOM, or RANDOMIZE, or PERSISTENT]
	 * +DeviceId=aaasdfsadfasd
	 * +DeviceId=sdahssdghsgfd
	 * +DeviceId=safvcgdsfgsgf
	 * +DeviceId=gsdgdsfgfafsf
	 *
	 * To deny all override and pretend to be shipping build:
	 * ===>Section:	[AccelByte.Dev]<summary>
	 * 	Key:		DiscardOverride=(BOOL)
	 * 		Example
	 * 			[AccelByte.Dev]
	 * 			DiscardOverride=true
	 *
	 *  @param Default The default value if there is no override found
	 *
	 *  @return String of DeviceID.
	 */
	static FString GetDevModeDeviceId(FString const& Default);

	/* Obtain the version of the AccelByte SDK plugin. */
	static FString GetPluginVersionAccelByteSDK();

	/* Obtain the version of the OnlineSubsystemAccelByte plugin. */
	static FString GetPluginVersionOnlineSubsystemAccelByte();
	
	/**
	 * @brief Try to sanitize the URL by removing trailing slashes
	 * 
	 */
	static FString SanitizeUrl(const FString& URL);

private:
	static bool FindAccelByteKeyFromTokens(const FString& AccelByteKey, FString& Value);

//To allow override for testing using mock class
protected:
#pragma region DEVICE_ID
	/**
	 * @brief Create a randomized 30 digit alpha-numeric DeviceID.
	 *
	 * @return Random string of DeviceID. 
	 */
	static FString RandomizeDeviceId(int64 Seed = FDateTime::UtcNow().ToUnixTimestamp());

	/**
	 * @brief Try to obtain DeviceID from a cached value if not found using the Default parameter and also store it into the cache
	 *
	 * @param Default 
	 */
	static FString GetOrSetIfDeviceIdNotFound(FString const& Default = "");

	/**
	 * @brief Get the development mode DeviceID override method from "DefaultEngine.ini"
	 *  	Section:	[AccelByte.Dev]
	 *  	Key:		DeviceIdOverrideMethod=(STRING)
	 *
	 * @return DeviceID override method.
	 */
	static EAccelByteDevModeDeviceIdMethod GetCurrentDeviceIdOverrideMethod();

	static FString AccelByteStoredSectionIdentifiers() { return FApp::GetProjectName() / FString(TEXT("Identifiers")); }
#pragma endregion
	
	static FString AccelByteStored() 
	{ 
		FString Result = TEXT("AccelByteStored");
#ifdef WITH_AUTOMATION_TESTS
		Result = FString::Printf(TEXT("%s-%s"), *Result, *GetFlightId());
#endif
		return Result; 
	} 
	static FString AccelByteStoredSectionIAM() { return FString(TEXT("IAM")); }
	static FString AccelByteStoredKeyAuthTrustId() { return FString(TEXT("auth-trust-id")); }
};

USTRUCT(BlueprintType)
struct ACCELBYTEUE4SDK_API FAccelByteModelsPubIp
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Web | Models | Ip")
		FString Ip {};
};

/**
 * @brief AccelByteNetUtilities 
 */
class ACCELBYTEUE4SDK_API FAccelByteNetUtilities
{
public:
	/**
	 * @brief Check whether specified URL is a valid URL format or not.
	 *
	 * @param Url Specified URL.
	 * 
	 * @return true if the URL is valid, and
	 * @return false if it is invalid.
	 */
	static bool IsValidUrl(FString const& Url);
};
