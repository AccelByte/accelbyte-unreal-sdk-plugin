// Copyright (c) 2022 AccelByte Inc. All Rights Reserved.
// This is licensed software from AccelByte Inc, for limitations
// and restrictions contact your company contract manager.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ReflectedTypeAccessors.h"
#include "Core/AccelByteDefines.h"

class ACCELBYTEUE4SDK_API FAccelByteArrayByteFStringConverter
{
public:
	/// <summary>
	/// 
	/// </summary>
	/// <param name="Bytes"></param>
	/// <param name="bIsFromString"> Is the byte represent string? else raw byte</param>
	/// <returns></returns>
	static FString BytesToFString(TArray<uint8> const& Bytes, bool bIsFromString)
	{
		int32 Count = Bytes.Num();
		const uint8* In = &Bytes[0];

		//Taken from UE source code
		FString Result;
		Result.Empty(Count);
		while (Count)
		{
			// Put the byte into an int16 and add 1 to it, this keeps anything from being put into the string as a null terminator
			int16 Value = *In;
			Value += bIsFromString ? 0 : 1;
			Result += TCHAR(Value);
			++In;
			Count--;
		}

		return Result;
	}

	static TArray<uint8> FStringToBytes(FString const& String)
	{
		TArray<uint8> Output;
		Output.AddUninitialized(String.Len());
		StringToBytes(String, Output.GetData(), String.Len());
		return Output;
	}
};


class ACCELBYTEUE4SDK_API FAccelByteJsonConverter
{
public:
	template<typename OutStructType>
	static bool JsonObjectStringToUStruct(FString const& JsonString, OutStructType * OutStruct)
	{
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(JsonString);

		if (!FJsonSerializer::Deserialize(JsonReader, JsonObject) || !JsonObject.IsValid())
		{
			UE_LOG(LogJson, Warning, TEXT("JsonObjectStringToUStruct - Unable to parse json=[%s]"), *JsonString);
			return false;
		}

		HandleUnidentifiedEnum(JsonObject, OutStructType::StaticStruct());
		RemoveEmptyDateTimeValues(JsonObject, OutStructType::StaticStruct());
		CoerceStringIntegerValues(JsonObject, OutStructType::StaticStruct());

		if (!FJsonObjectConverter::JsonObjectToUStruct(JsonObject.ToSharedRef(), OutStruct, 0, 0))
		{
			UE_LOG(LogJson, Warning, TEXT("JsonObjectStringToUStruct - Unable to deserialize. json=[%s]"), *JsonString);
			return false;
		}

		return true;
	}

	template<typename OutStructType>
	static bool JsonArrayStringToUStruct(FString const& JsonString, TArray<OutStructType> * OutStructArray)
	{
		TArray<TSharedPtr<FJsonValue>> JsonArray;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(JsonString);

		if (!FJsonSerializer::Deserialize(JsonReader, JsonArray))
		{
			UE_LOG(LogJson, Warning, TEXT("JsonArrayStringToUStruct - Unable to parse. json=[%s]"), *JsonString);
			return false;
		}
		
		for (const auto& Value : JsonArray)
		{
			HandleUnidentifiedEnum(Value->AsObject(), OutStructType::StaticStruct());
			RemoveEmptyDateTimeValues(Value->AsObject(), OutStructType::StaticStruct());
			CoerceStringIntegerValues(Value->AsObject(), OutStructType::StaticStruct());
		}

		if (!FJsonObjectConverter::JsonArrayToUStruct(JsonArray, OutStructArray, 0, 0))
		{
			UE_LOG(LogJson, Warning, TEXT("JsonArrayStringToUStruct - Error parsing one of the elements. json=[%s]"), *JsonString);
			return false;
		}
		return true;
	}

	// UE's converter fails the whole struct on an empty date string. Drop such values, in nested structs and arrays
	// of structs (not bare date arrays or maps), so the FDateTime keeps its default instead (e.g. a challenge
	// progress period while a streak break is held).
	static void RemoveEmptyDateTimeValues(TSharedPtr<FJsonObject> const& JsonObject, UStruct const* Definition)
	{
		if (!JsonObject.IsValid() || Definition == nullptr)
		{
			return;
		}

		for (TFieldIterator<FProperty> PropertyIt(Definition); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			const TSharedPtr<FJsonValue> JsonValue = JsonObject->TryGetField(Property->GetName());
			if (!JsonValue.IsValid() || JsonValue->IsNull())
			{
				continue;
			}

			if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
			{
				if (StructProperty->Struct == TBaseStructure<FDateTime>::Get())
				{
					FString DateString;
					if (JsonValue->Type == EJson::String && JsonValue->TryGetString(DateString) && DateString.IsEmpty())
					{
						JsonObject->RemoveField(Property->GetName());
					}
				}
				else if (JsonValue->Type == EJson::Object)
				{
					RemoveEmptyDateTimeValues(JsonValue->AsObject(), StructProperty->Struct);
				}
			}
			else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				FStructProperty* InnerStructProperty = CastField<FStructProperty>(ArrayProperty->Inner);
				if (InnerStructProperty == nullptr || JsonValue->Type != EJson::Array)
				{
					continue;
				}
				for (TSharedPtr<FJsonValue> const& Item : JsonValue->AsArray())
				{
					if (Item.IsValid() && Item->Type == EJson::Object)
					{
						RemoveEmptyDateTimeValues(Item->AsObject(), InnerStructProperty->Struct);
					}
				}
			}
		}
	}

	// UE 5.9 rejects a JSON string that is not a whole integer (e.g. "" or "abc") for an integer property and fails
	// the whole struct; earlier engines parsed it with Atoi64, so "" became 0. Restore that for such strings, in
	// nested structs and arrays (e.g. an empty sequenceID on a lobby notification). Whole integers are left alone.
	static void CoerceStringIntegerValues(TSharedPtr<FJsonObject> const& JsonObject, UStruct const* Definition)
	{
		if (!JsonObject.IsValid() || Definition == nullptr)
		{
			return;
		}

		for (TFieldIterator<FProperty> PropertyIt(Definition); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			const TSharedPtr<FJsonValue> JsonValue = JsonObject->TryGetField(Property->GetName());
			if (!JsonValue.IsValid() || JsonValue->IsNull())
			{
				continue;
			}

			if (IsPlainIntegerProperty(Property))
			{
				if (const TSharedPtr<FJsonValue> Coerced = CoerceStringInteger(JsonValue))
				{
					JsonObject->SetField(Property->GetName(), Coerced);
				}
			}
			else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
			{
				if (JsonValue->Type == EJson::Object)
				{
					CoerceStringIntegerValues(JsonValue->AsObject(), StructProperty->Struct);
				}
			}
			else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				if (JsonValue->Type != EJson::Array)
				{
					continue;
				}
				FStructProperty* InnerStructProperty = CastField<FStructProperty>(ArrayProperty->Inner);
				const bool bIntegerArray = IsPlainIntegerProperty(ArrayProperty->Inner);
				if (InnerStructProperty == nullptr && !bIntegerArray)
				{
					continue;
				}
				TArray<TSharedPtr<FJsonValue>> Items = JsonValue->AsArray();
				bool bChanged = false;
				for (TSharedPtr<FJsonValue>& Item : Items)
				{
					if (!Item.IsValid())
					{
						continue;
					}
					if (InnerStructProperty != nullptr && Item->Type == EJson::Object)
					{
						CoerceStringIntegerValues(Item->AsObject(), InnerStructProperty->Struct);
					}
					else if (bIntegerArray)
					{
						if (const TSharedPtr<FJsonValue> Coerced = CoerceStringInteger(Item))
						{
							Item = Coerced;
							bChanged = true;
						}
					}
				}
				if (bChanged)
				{
					JsonObject->SetArrayField(Property->GetName(), Items);
				}
			}
		}
	}

	static void HandleUnidentifiedEnum(TSharedPtr<FJsonObject> const& JsonObject, UStruct const* Definition)
	{
		for (TFieldIterator<FProperty> PropertyIt(Definition); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			const TSharedPtr<FJsonValue> JsonValue = JsonObject->TryGetField(Property->GetName());
			if (!JsonValue.IsValid())
			{
				continue;
			}

			if (FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
			{
				int64 IntValue = 0;
				const UEnum* Enum = EnumProperty->GetEnum();
				if (Enum == nullptr)
				{
					continue;
				}
				if (!JsonValue->IsNull())
				{
					IntValue = EnumJsonValueToInt64(Enum, JsonValue);
				}
				FString EnumPropertyName = FJsonObjectConverter::StandardizeCase(Property->GetName());
				FString ValueAsString = Enum->GetNameByValue(IntValue).ToString();
				JsonObject->SetStringField(EnumPropertyName, ValueAsString);
			}
			else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				if (JsonValue->Type != EJson::Array)
				{
					continue;
				}
				if (FEnumProperty* ArrayEnumProperty = CastField<FEnumProperty>(ArrayProperty->Inner))
				{
					const TArray<TSharedPtr<FJsonValue>> ArrayValues = JsonValue->AsArray();
					int ArrayItem = ArrayValues.Num();
					TArray<TSharedPtr<FJsonValue>> NewArrayValues;
					for (int Index = 0; Index != ArrayItem; ++Index)
					{
						const TSharedPtr<FJsonValue> Value = ArrayValues[Index];
						int64 IntValue = 0;
						const UEnum* Enum = ArrayEnumProperty->GetEnum();
						if (Enum == nullptr)
						{
							continue;
						}
						if (!Value->IsNull())
						{
							IntValue = EnumJsonValueToInt64(Enum, Value);
						}
						FString ValueAsString = Enum->GetNameByValue(IntValue).ToString();
						NewArrayValues.Add(MakeShareable(new FJsonValueString(ValueAsString)));

					}
					JsonObject->SetArrayField(Property->GetName(), NewArrayValues);
				}

			}
			else if (!JsonValue->IsNull() && JsonValue->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> Object = JsonValue->AsObject();
				HandleUnidentifiedEnum(Object, Property->GetOwnerStruct());
			}
		}
	}

	// An integer property that is not enum-backed (FEnumProperty is not numeric; a byte property can carry an enum).
	static bool IsPlainIntegerProperty(FProperty const* Property)
	{
		FNumericProperty const* NumericProperty = CastField<FNumericProperty>(Property);
		return NumericProperty != nullptr && NumericProperty->IsInteger() && NumericProperty->GetIntPropertyEnum() == nullptr;
	}

	// A number value with the pre-5.9 Atoi64 result for a string that is not a whole integer; null otherwise.
	static TSharedPtr<FJsonValue> CoerceStringInteger(TSharedPtr<FJsonValue> const& Value)
	{
		if (!Value.IsValid() || Value->Type != EJson::String)
		{
			return nullptr;
		}

		const FString Text = Value->AsString();
		const FString Trimmed = Text.TrimStartAndEnd();
		const TCHAR* Start = *Trimmed;
		TCHAR* End = nullptr;
		FCString::Strtoi64(Start, &End, 10);
		if (!Trimmed.IsEmpty() && End != Start && *End == TEXT('\0'))
		{
			return nullptr;
		}

		return MakeShared<FJsonValueNumber>(static_cast<double>(FCString::Atoi64(*Text)));
	}

	static int64 EnumJsonValueToInt64(UEnum const* Enum, TSharedPtr<FJsonValue> const& Value)
	{
		if (Enum == nullptr)
		{
			return 0;
		}

		int64 ValueInt = 0;
		if (Value->Type == EJson::String)
		{
			FString ValueAsString = Value->AsString();
			ValueInt = Enum->GetValueByName(FName(*ValueAsString));
			if (ValueInt == INDEX_NONE)
			{
				UE_LOG(LogJson, Warning, TEXT("EnumJsonValueToInt64 - Unknown Enum value %s"), *ValueAsString);
				ValueInt = 0;
			}
		}
		else if (Value->Type == EJson::Number)
		{
			ValueInt = (int64)Value->AsNumber();
			if (Enum->GetNameByValue(ValueInt) == NAME_None)
			{
				UE_LOG(LogJson, Warning, TEXT("EnumJsonValueToInt64 - Unknown Enum value %lli"), ValueInt);
				ValueInt = 0;
			}
		}
		return ValueInt;
	}
};