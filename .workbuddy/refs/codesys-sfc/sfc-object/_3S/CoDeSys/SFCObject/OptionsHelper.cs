using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.WorkspaceObject;

namespace _3S.CoDeSys.SFCObject;

internal abstract class OptionsHelper
{
	public static readonly string LIBRARY_TITLE = "LibraryTitle";

	public static readonly string LIBRARY_COMPANY = "LibraryCompany";

	public static readonly string LIBRARY_VERSION = "LibraryVersion";

	public static readonly string LIBRARY_NAMESPACE = "LibraryNamespace";

	public static readonly string CALCACTIVETRANSONLY = "CalcActiveTransOnly";

	private static readonly string USEDEFAULTS = "UseDefaults";

	private static readonly string[] FLAGS_USE = new string[15]
	{
		"FlagUseEnableLimit", "FlagUseInit", "FlagUseReset", "FlagUseQuitError", "FlagUsePause", "FlagUseError", "FlagUseTrans", "FlagUseErrorStep", "FlagUseErrorPOU", "FlagUseCurrentStep",
		"FlagUseTip", "FlagUseTipMode", "DUMMY", "FlagUseSFCErrorAnalyzation", "FlagUseSFCErrorAnalyzationTable"
	};

	private static readonly string[] FLAGS_DECLARE = new string[15]
	{
		"FlagDeclareEnableLimit", "FlagDeclareInit", "FlagDeclareReset", "FlagDeclareQuitError", "FlagDeclarePause", "FlagDeclareError", "FlagDeclareTrans", "FlagDeclareErrorStep", "FlagDeclareErrorPOU", "FlagDeclareCurrentStep",
		"FlagDeclareTip", "FlagDeclareTipMode", "DUMMY", "FlagDeclareSFCErrorAnalyzation", "FlagDeclareSFCErrorAnalyzationTable"
	};

	public static readonly string DEFAULT_LIBTITLE = "IecSfc";

	public static readonly string DEFAULT_LIBCOMPANY = "System";

	public static readonly string DEFAULT_LIBVERSION = "3.4.2.0";

	public static readonly string DEFAULT_LIBNAMESPACE = "IecSfc";

	public static readonly bool DEFAULT_CALCACTIVETRANSONLY = false;

	public static readonly bool DEFAULT_USEDEFAULTS = true;

	public static readonly string SUB_KEY = "{F66C7017-BDD8-4114-926C-81D6D687E35F}";

	public static readonly Guid GUID_WORKSPACE_OBJECT = new Guid("{6470A90F-B7CB-43ac-9AE5-94B2338B4573}");

	public static string LibraryTitle
	{
		get
		{
			if (OptionKey.HasValue(LIBRARY_TITLE, typeof(string)))
			{
				return (string)OptionKey[LIBRARY_TITLE];
			}
			return DEFAULT_LIBTITLE;
		}
		set
		{
			OptionKey[LIBRARY_TITLE] = value;
		}
	}

	public static string LibraryCompany
	{
		get
		{
			if (OptionKey.HasValue(LIBRARY_COMPANY, typeof(string)))
			{
				return (string)OptionKey[LIBRARY_COMPANY];
			}
			return DEFAULT_LIBCOMPANY;
		}
		set
		{
			OptionKey[LIBRARY_COMPANY] = value;
		}
	}

	public static string LibraryVersion
	{
		get
		{
			if (OptionKey.HasValue(LIBRARY_VERSION, typeof(string)))
			{
				return (string)OptionKey[LIBRARY_VERSION];
			}
			return DEFAULT_LIBVERSION;
		}
		set
		{
			OptionKey[LIBRARY_VERSION] = value;
		}
	}

	public static string LibraryNamespace
	{
		get
		{
			if (OptionKey.HasValue(LIBRARY_NAMESPACE, typeof(string)))
			{
				return (string)OptionKey[LIBRARY_NAMESPACE];
			}
			return DEFAULT_LIBNAMESPACE;
		}
		set
		{
			OptionKey[LIBRARY_NAMESPACE] = value;
		}
	}

	public static bool CalcActiveTransOnly
	{
		get
		{
			if (OptionKey.HasValue(CALCACTIVETRANSONLY, typeof(bool)))
			{
				return (bool)OptionKey[CALCACTIVETRANSONLY];
			}
			return DEFAULT_CALCACTIVETRANSONLY;
		}
		set
		{
			OptionKey[CALCACTIVETRANSONLY] = value;
		}
	}

	public static bool UseDefaults
	{
		get
		{
			if (OptionKey.HasValue(USEDEFAULTS, typeof(bool)))
			{
				return (bool)OptionKey[USEDEFAULTS];
			}
			return DEFAULT_USEDEFAULTS;
		}
		set
		{
			OptionKey[USEDEFAULTS] = value;
		}
	}

	private static IOptionKey OptionKey
	{
		get
		{
			if (APEnvironment.OptionStorage.GetRootKey((OptionRoot)0).HasSubKey(SUB_KEY))
			{
				return APEnvironment.OptionStorage.GetRootKey((OptionRoot)0).CreateSubKey(SUB_KEY);
			}
			return APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);
		}
	}

	public static bool GetFlagUse(Flags flag)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		if (OptionKey.HasValue(FLAGS_USE[flag], typeof(bool)))
		{
			return (bool)OptionKey[FLAGS_USE[flag]];
		}
		return false;
	}

	public static void SetFlagUse(Flags flag, bool bValue)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		OptionKey[FLAGS_USE[flag]] = bValue;
	}

	public static bool GetFlagDeclare(Flags flag)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		if (OptionKey.HasValue(FLAGS_DECLARE[flag], typeof(bool)))
		{
			return (bool)OptionKey[FLAGS_DECLARE[flag]];
		}
		return true;
	}

	public static void SetFlagDeclare(Flags flag, bool bValue)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		OptionKey[FLAGS_DECLARE[flag]] = bValue;
	}

	public static IMetaObject GetOptionsObjectToModify(int nProjectHandle)
	{
		if (!APEnvironment.ObjectMgr.ExistsObject(nProjectHandle, GUID_WORKSPACE_OBJECT))
		{
			IWorkspaceObject val = APEnvironment.CreateWorkspaceObject();
			APEnvironment.ObjectMgr.AddObject(nProjectHandle, Guid.Empty, GUID_WORKSPACE_OBJECT, (IObject)(object)val, "Project Settings", -1);
		}
		return APEnvironment.ObjectMgr.GetObjectToModify(nProjectHandle, GUID_WORKSPACE_OBJECT);
	}
}
