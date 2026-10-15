using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal static class OptionsHelper
{
	public const int AUTOCONNECT_FIRSTTIME = 0;

	public const int AUTOCONNECT_ENABLED = 1;

	public const int AUTOCONNECT_DISABLED = 2;

	private static readonly string AUTO_CONNECT;

	private static readonly string DEFAULT_PAGE_WIDTH;

	private static readonly string DEFAULT_PAGE_HEIGHT;

	private static readonly string DEFAULT_MARGIN_WIDTH;

	private static readonly string ADVISE_ADVANCEDROUTING;

	private static readonly string DISPLAY_GRID;

	private static readonly string PREPARE_VALUES_ONLINE;

	private static readonly string LINE_COLORS;

	private static readonly string PRINT_FIT_METHOD;

	private static readonly string PRINT_SCALE;

	private static readonly string FONT;

	private static readonly string FONT_SIZE;

	private static readonly string SHOW_BOX_ICON;

	private static readonly string SUB_KEY;

	private static readonly string IEC_TEXTEDIT_SUB_KEY;

	private static readonly string MONITORING_FOREGROUND_COLOR;

	private static readonly string MONITORING_BACKGROUND_COLOR;

	private static readonly string MONITORING_FLOAT_PRECISION;

	private static readonly string MONITORING_STRING_LENGTH;

	private static readonly string FLOW_CONTROL_FOREGROUND_COLOR;

	private static readonly string FLOW_CONTROL_BACKGROUND_COLOR;

	private static bool _bFontChanged;

	private static bool _bFontSizeChanged;

	private static readonly TypeConverter COLOR_CONVERTER;

	public static bool FontChanged
	{
		get
		{
			if (!_bFontChanged)
			{
				return _bFontSizeChanged;
			}
			return true;
		}
	}

	public static bool ShowBoxIcon
	{
		get
		{
			if (OptionKey.HasValue(SHOW_BOX_ICON, typeof(bool)))
			{
				return (bool)OptionKey[SHOW_BOX_ICON];
			}
			return false;
		}
		set
		{
			OptionKey[SHOW_BOX_ICON] = value;
		}
	}

	public static LDictionary<TypeClass, Color> LineColors
	{
		get
		{
			//IL_0053: Unknown result type (might be due to invalid IL or missing references)
			if (OptionKey.HasValue(LINE_COLORS, typeof(ArrayList)))
			{
				LDictionary<TypeClass, Color> lDictionary = new LDictionary<TypeClass, Color>();
				{
					foreach (object item in (ArrayList)OptionKey[LINE_COLORS])
					{
						if (item is LineColorStorage)
						{
							lDictionary[((LineColorStorage)item).Type] = ((LineColorStorage)item).Color;
						}
					}
					return lDictionary;
				}
			}
			return new LDictionary<TypeClass, Color>();
		}
		set
		{
			//IL_001a: Unknown result type (might be due to invalid IL or missing references)
			ArrayList arrayList = new ArrayList();
			foreach (KeyValuePair<TypeClass, Color> item in value)
			{
				arrayList.Add(new LineColorStorage(item.Key, item.Value));
			}
			OptionKey[LINE_COLORS] = arrayList;
		}
	}

	public static string Font
	{
		get
		{
			if (OptionKey.HasValue(FONT, typeof(string)))
			{
				return (string)OptionKey[FONT];
			}
			return FontFamily.GenericSansSerif.Name;
		}
		set
		{
			if (Font != value)
			{
				_bFontChanged = true;
			}
			OptionKey[FONT] = value;
		}
	}

	public static float FontSize
	{
		get
		{
			if (OptionKey.HasValue(FONT_SIZE, typeof(float)))
			{
				return (float)OptionKey[FONT_SIZE];
			}
			return 8.25f;
		}
		set
		{
			if (FontSize != value)
			{
				_bFontSizeChanged = true;
			}
			OptionKey[FONT_SIZE] = value;
		}
	}

	public static int PrintFitMethod
	{
		get
		{
			if (OptionKey.HasValue(PRINT_FIT_METHOD, typeof(int)))
			{
				if ((int)OptionKey[PRINT_FIT_METHOD] <= 1)
				{
					return (int)OptionKey[PRINT_FIT_METHOD];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			OptionKey[PRINT_FIT_METHOD] = ((value <= 1) ? value : 0);
		}
	}

	public static float PrintScale
	{
		get
		{
			if (OptionKey.HasValue(PRINT_SCALE, typeof(float)))
			{
				return (float)OptionKey[PRINT_SCALE];
			}
			return 1f;
		}
		set
		{
			OptionKey[PRINT_SCALE] = value;
		}
	}

	public static bool AdviseAdvancedRouting
	{
		get
		{
			if (UserProjectOptionKey.HasValue(ADVISE_ADVANCEDROUTING, typeof(bool)))
			{
				return (bool)UserProjectOptionKey[ADVISE_ADVANCEDROUTING];
			}
			return true;
		}
		set
		{
			UserProjectOptionKey[ADVISE_ADVANCEDROUTING] = value;
		}
	}

	public static bool PrepareValuesOnline
	{
		get
		{
			if (OptionKey.HasValue(PREPARE_VALUES_ONLINE, typeof(bool)))
			{
				return (bool)OptionKey[PREPARE_VALUES_ONLINE];
			}
			return false;
		}
		set
		{
			OptionKey[PREPARE_VALUES_ONLINE] = value;
		}
	}

	public static bool DisplayGrid
	{
		get
		{
			if (OptionKey.HasValue(DISPLAY_GRID, typeof(bool)))
			{
				return (bool)OptionKey[DISPLAY_GRID];
			}
			return false;
		}
		set
		{
			OptionKey[DISPLAY_GRID] = value;
		}
	}

	public static int AutoConnect
	{
		get
		{
			if (OptionKey.HasValue(AUTO_CONNECT, typeof(int)))
			{
				return (int)OptionKey[AUTO_CONNECT];
			}
			return 0;
		}
		set
		{
			OptionKey[AUTO_CONNECT] = value;
		}
	}

	public static int DefaultPageWidth
	{
		get
		{
			if (OptionKey.HasValue(DEFAULT_PAGE_WIDTH, typeof(int)))
			{
				return (int)OptionKey[DEFAULT_PAGE_WIDTH];
			}
			return 72;
		}
		set
		{
			OptionKey[DEFAULT_PAGE_WIDTH] = value;
		}
	}

	public static int DefaultPageHeight
	{
		get
		{
			if (OptionKey.HasValue(DEFAULT_PAGE_HEIGHT, typeof(int)))
			{
				return (int)OptionKey[DEFAULT_PAGE_HEIGHT];
			}
			return 96;
		}
		set
		{
			OptionKey[DEFAULT_PAGE_HEIGHT] = value;
		}
	}

	public static int DefaultMarginWidth
	{
		get
		{
			if (OptionKey.HasValue(DEFAULT_MARGIN_WIDTH, typeof(int)))
			{
				return (int)OptionKey[DEFAULT_MARGIN_WIDTH];
			}
			return 12;
		}
		set
		{
			OptionKey[DEFAULT_MARGIN_WIDTH] = value;
		}
	}

	public static Color FlowControlForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(FLOW_CONTROL_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[FLOW_CONTROL_FOREGROUND_COLOR]);
			}
			return Color.Black;
		}
		set
		{
			IECTextEditOptionKey[FLOW_CONTROL_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static Color FlowControlBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(FLOW_CONTROL_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[FLOW_CONTROL_BACKGROUND_COLOR]);
			}
			return Color.PaleGreen;
		}
		set
		{
			IECTextEditOptionKey[FLOW_CONTROL_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static Color MonitoringForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MONITORING_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MONITORING_FOREGROUND_COLOR]);
			}
			return Color.Black;
		}
		set
		{
			IECTextEditOptionKey[MONITORING_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static Color MonitoringBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MONITORING_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MONITORING_BACKGROUND_COLOR]);
			}
			return Color.PeachPuff;
		}
		set
		{
			IECTextEditOptionKey[MONITORING_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static int MonitoringFloatPrecision
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MONITORING_FLOAT_PRECISION, typeof(int)))
			{
				return (int)IECTextEditOptionKey[MONITORING_FLOAT_PRECISION];
			}
			return 3;
		}
		set
		{
			IECTextEditOptionKey[MONITORING_FLOAT_PRECISION] = value;
		}
	}

	public static int MonitoringStringLength
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MONITORING_STRING_LENGTH, typeof(int)))
			{
				return (int)IECTextEditOptionKey[MONITORING_STRING_LENGTH];
			}
			return 10;
		}
		set
		{
			IECTextEditOptionKey[MONITORING_STRING_LENGTH] = value;
		}
	}

	public static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	private static IOptionKey UserProjectOptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)5).CreateSubKey(SUB_KEY);

	private static IOptionKey IECTextEditOptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(IEC_TEXTEDIT_SUB_KEY);

	static OptionsHelper()
	{
		AUTO_CONNECT = "AutoConnect";
		DEFAULT_PAGE_WIDTH = "DefaultPageWidth";
		DEFAULT_PAGE_HEIGHT = "DefaultPageHeight";
		DEFAULT_MARGIN_WIDTH = "DefaultMarginWidth";
		ADVISE_ADVANCEDROUTING = "AdviseAdvancedRouting";
		DISPLAY_GRID = "DisplayGrid";
		PREPARE_VALUES_ONLINE = "PrepareValuesOnline";
		LINE_COLORS = "LineColors";
		PRINT_FIT_METHOD = "PrintFitMethod";
		PRINT_SCALE = "PrintScale";
		FONT = "Font";
		FONT_SIZE = "FontSize";
		SHOW_BOX_ICON = "ShowBoxIcon";
		SUB_KEY = "{43AE06BC-C226-4d9e-B428-430794D7E20E}";
		IEC_TEXTEDIT_SUB_KEY = "{E364D5B6-081C-495e-B183-7B798ACF5144}";
		MONITORING_FOREGROUND_COLOR = "MonitoringForegroundColor";
		MONITORING_BACKGROUND_COLOR = "MonitoringBackgroundColor";
		MONITORING_FLOAT_PRECISION = "MonitoringFloatPrecision";
		MONITORING_STRING_LENGTH = "MonitoringStringLength";
		FLOW_CONTROL_FOREGROUND_COLOR = "FlowControlForegroundColor";
		FLOW_CONTROL_BACKGROUND_COLOR = "FlowControlBackgroundColor";
		_bFontChanged = false;
		_bFontSizeChanged = false;
		COLOR_CONVERTER = TypeDescriptor.GetConverter(typeof(Color));
	}
}
