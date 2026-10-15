using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class SmartCodingOptionsHelper
{
	private static readonly string ENABLE_AUTODECLARE = "EnableAutoDeclare";

	private static readonly string ENABLE_INTELLISENSE = "EnableIntelliSense";

	private static readonly string ENABLE_COOLINTELLISENSE = "EnableCoolIntelliSense";

	private static readonly string ENABLE_AUTOFORMAT = "EnableAutoFormat";

	private static readonly string SUB_KEY = "{24F0D403-55B9-41af-A07F-8C46BDAEEF8E}";

	private static readonly string ENABLE_FBAUTONAME = "EnableFBAutoNames";

	private static readonly string ENABLE_PRECOMCHECK = "EnablePrecomCheck";

	public static bool EnablePreCompileCheck
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_PRECOMCHECK, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_PRECOMCHECK];
			}
			return true;
		}
		set
		{
			OptionKey[ENABLE_PRECOMCHECK] = value;
		}
	}

	public static bool EnableFBAutoName
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_FBAUTONAME, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_FBAUTONAME];
			}
			return true;
		}
		set
		{
			OptionKey[ENABLE_FBAUTONAME] = value;
		}
	}

	public static bool EnableAutoDeclare
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_AUTODECLARE, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_AUTODECLARE];
			}
			return true;
		}
		set
		{
			OptionKey[ENABLE_AUTODECLARE] = value;
		}
	}

	public static bool EnableIntelliSense
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_INTELLISENSE, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_INTELLISENSE];
			}
			return true;
		}
		set
		{
			OptionKey[ENABLE_INTELLISENSE] = value;
		}
	}

	public static bool EnableCoolIntelliSense
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_COOLINTELLISENSE, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_COOLINTELLISENSE];
			}
			return false;
		}
		set
		{
			OptionKey[ENABLE_COOLINTELLISENSE] = value;
		}
	}

	public static bool EnableAutoFormat
	{
		get
		{
			if (OptionKey.HasValue(ENABLE_AUTOFORMAT, typeof(bool)))
			{
				return (bool)OptionKey[ENABLE_AUTOFORMAT];
			}
			return true;
		}
		set
		{
			OptionKey[ENABLE_AUTOFORMAT] = value;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);
}
