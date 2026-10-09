using System;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class OptionsHelper
{
	private static readonly string STEP_HEIGHT = "StepHeight";

	private static readonly string STEP_WIDTH = "StepWidth";

	private static readonly string ACTION_WIDTH = "ActionWidth";

	private static readonly string QUALIFIER_WIDTH = "QualifierWidth";

	private static readonly string PROPERTY_WIDTH = "PropertyWidth";

	private static readonly string SHOWPROPERTY_NAME = "Show.{0}.{1}.Name";

	private static readonly string SHOWPROPERTY_VALUE = "Show.{0}.{1}.Value";

	private static readonly string SHOW_ONLINE_STEPTIME = "Show.Online.StepTime";

	private static readonly string STEP_ACTION_DEFAULT_INSERTION = "ActionRefMethod";

	private static readonly string SHOW_EMBEDDED = "ShowEmbeddedObjects";

	public static readonly string SUB_KEY = "{9EECAD13-5008-41df-8D4B-C32990C15E8B}";

	public static int StepHeight
	{
		get
		{
			if (OptionKey.HasValue(STEP_HEIGHT, typeof(int)))
			{
				return (int)OptionKey[STEP_HEIGHT];
			}
			return 2;
		}
		set
		{
			OptionKey[STEP_HEIGHT] = value;
		}
	}

	public static int StepWidth
	{
		get
		{
			if (OptionKey.HasValue(STEP_WIDTH, typeof(int)))
			{
				return (int)OptionKey[STEP_WIDTH];
			}
			return 6;
		}
		set
		{
			OptionKey[STEP_WIDTH] = value;
		}
	}

	public static int QualifierWidth
	{
		get
		{
			if (OptionKey.HasValue(QUALIFIER_WIDTH, typeof(int)))
			{
				return (int)OptionKey[QUALIFIER_WIDTH];
			}
			return 3;
		}
		set
		{
			OptionKey[QUALIFIER_WIDTH] = value;
		}
	}

	public static int ActionWidth
	{
		get
		{
			if (OptionKey.HasValue(ACTION_WIDTH, typeof(int)))
			{
				return (int)OptionKey[ACTION_WIDTH];
			}
			return 6;
		}
		set
		{
			OptionKey[ACTION_WIDTH] = value;
		}
	}

	public static int PropertyWidth
	{
		get
		{
			if (OptionKey.HasValue(PROPERTY_WIDTH, typeof(int)))
			{
				return (int)OptionKey[PROPERTY_WIDTH];
			}
			return 6;
		}
		set
		{
			OptionKey[PROPERTY_WIDTH] = value;
		}
	}

	public static bool ShowOnlineStepTime
	{
		get
		{
			if (OptionKey.HasValue(SHOW_ONLINE_STEPTIME, typeof(bool)))
			{
				return (bool)OptionKey[SHOW_ONLINE_STEPTIME];
			}
			return true;
		}
		set
		{
			OptionKey[SHOW_ONLINE_STEPTIME] = value;
		}
	}

	public static int StepActionsDefaultInsertionMethod
	{
		get
		{
			if (OptionKey.HasValue(STEP_ACTION_DEFAULT_INSERTION, typeof(int)))
			{
				return Math.Min((int)OptionKey[STEP_ACTION_DEFAULT_INSERTION], 2);
			}
			return 2;
		}
		set
		{
			OptionKey[STEP_ACTION_DEFAULT_INSERTION] = value;
		}
	}

	public static bool ShowEmbeddedObjects
	{
		get
		{
			if (OptionKey.HasValue(SHOW_EMBEDDED, typeof(bool)))
			{
				return (bool)OptionKey[SHOW_EMBEDDED];
			}
			return true;
		}
		set
		{
			OptionKey[SHOW_EMBEDDED] = value;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	public static bool GetShowPropertyName(string stClass, Guid attributeGuid)
	{
		string text = string.Format(SHOWPROPERTY_NAME, stClass, attributeGuid.ToString());
		if (OptionKey.HasValue(text, typeof(bool)))
		{
			return (bool)OptionKey[text];
		}
		return false;
	}

	public static bool GetShowPropertyValue(string stClass, Guid attributeGuid)
	{
		string text = string.Format(SHOWPROPERTY_VALUE, stClass, attributeGuid.ToString());
		if (OptionKey.HasValue(text, typeof(bool)))
		{
			return (bool)OptionKey[text];
		}
		return false;
	}

	public static void SetShowPropertyName(string stClass, Guid attributeGuid, bool bShow)
	{
		string text = string.Format(SHOWPROPERTY_NAME, stClass, attributeGuid.ToString());
		OptionKey[text] = bShow;
	}

	public static void SetShowPropertyValue(string stClass, Guid attributeGuid, bool bShow)
	{
		string text = string.Format(SHOWPROPERTY_VALUE, stClass, attributeGuid.ToString());
		OptionKey[text] = bShow;
	}
}
