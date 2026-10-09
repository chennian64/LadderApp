using System;
using System.Linq;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class PinGroupStateOption
{
	public static readonly string SUB_KEY = "{6449F234-DF9F-4DA5-90AD-5994A6029F73}";

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)5).CreateSubKey(SUB_KEY);

	public static Guid[] GetAllObjectsWithPinGroups
	{
		get
		{
			string[] subKeyNames = OptionKey.SubKeyNames;
			if (subKeyNames.Any())
			{
				return subKeyNames.Select((string stGuid) => Guid.Parse(stGuid)).ToArray();
			}
			return new Guid[0];
		}
	}

	private static IOptionKey GetOptionKeyObjectGuid(string stGuid)
	{
		return OptionKey.CreateSubKey(stGuid);
	}

	private static IOptionKey GetOptionKeyBoxId(string stGuid, string stBoxId)
	{
		return GetOptionKeyObjectGuid(stGuid).CreateSubKey(stBoxId);
	}

	public static bool GetExpanded(Guid guid, long lIdBox, string stGroupName)
	{
		string stGuid = guid.ToString();
		string stBoxId = lIdBox.ToString();
		if (GetOptionKeyBoxId(stGuid, stBoxId).HasValue(stGroupName, typeof(bool)))
		{
			return (bool)GetOptionKeyBoxId(stGuid, stBoxId)[stGroupName];
		}
		return true;
	}

	public static void SetExpanded(Guid guid, long lIdBox, string stGroupName, bool bExpanded)
	{
		string stGuid = guid.ToString();
		string stBoxId = lIdBox.ToString();
		GetOptionKeyBoxId(stGuid, stBoxId)[stGroupName] = bExpanded;
	}

	public static string[] GetAllPinGroupsOfBox(Guid guid, long lIdBox)
	{
		string stGuid = guid.ToString();
		string stBoxId = lIdBox.ToString();
		return GetOptionKeyBoxId(stGuid, stBoxId).ValueNames;
	}

	public static void RemovePinGroupOfBox(Guid guid, long lIdBox, string stGroupName)
	{
		string stGuid = guid.ToString();
		string stBoxId = lIdBox.ToString();
		GetOptionKeyBoxId(stGuid, stBoxId).DeleteValue(stGroupName);
	}

	public static long[] GetAllBoxesWithPinGroups(Guid guid)
	{
		string[] subKeyNames = GetOptionKeyObjectGuid(guid.ToString()).SubKeyNames;
		if (subKeyNames.Any())
		{
			return subKeyNames.Select((string st) => long.Parse(st)).ToArray();
		}
		return new long[0];
	}

	public static void RemoveAllPinGroupsOfBox(Guid stGuid, long lBoxId)
	{
		GetOptionKeyObjectGuid(stGuid.ToString()).DeleteSubKey(lBoxId.ToString());
	}

	public static void RemoveObject(Guid stGuid)
	{
		OptionKey.DeleteSubKey(stGuid.ToString());
	}
}
