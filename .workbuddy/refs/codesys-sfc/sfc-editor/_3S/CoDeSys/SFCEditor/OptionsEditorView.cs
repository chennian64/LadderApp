using System;
using System.Linq;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class OptionsEditorView
{
	public static readonly string SUB_KEY = "{6C1303D4-057D-44B9-A260-B46562675D4E}";

	private static readonly string ZOOM_FACTOR = "ZoomFactor";

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)5).CreateSubKey(SUB_KEY);

	public static Guid[] GetAllEditorViews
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

	public static float GetZoomFactor(Guid guid)
	{
		string stGuid = guid.ToString();
		float result = 1f;
		if (GetOptionKeyObjectGuid(stGuid).HasValue(ZOOM_FACTOR, typeof(float)))
		{
			return (float)GetOptionKeyObjectGuid(stGuid)[ZOOM_FACTOR];
		}
		return result;
	}

	public static void SetZoomFactor(Guid guid, float fZoomFactor)
	{
		string stGuid = guid.ToString();
		fZoomFactor.ToString();
		GetOptionKeyObjectGuid(stGuid)[ZOOM_FACTOR] = fZoomFactor;
	}

	public static void RemoveObject(Guid stGuid)
	{
		OptionKey.DeleteSubKey(stGuid.ToString());
	}
}
