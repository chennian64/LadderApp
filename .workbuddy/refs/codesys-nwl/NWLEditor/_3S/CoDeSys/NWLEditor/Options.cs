using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.NWLEditor;

internal class Options : IAdapterOptions
{
	private static IAdapterOptions _instance;

	private static readonly string FONT;

	private static readonly string FONT_SIZE;

	private static readonly string LINE_HIGHLIGHT;

	private static readonly string LINE_HIGHLIGHT_COLOR;

	private static readonly string MARGIN_BACKGROUND_COLOR;

	private static readonly string MARGIN_FOREGROUND_COLOR;

	private static readonly string MARGIN_HIGHLIGHT_COLOR;

	private static readonly string MARGIN_FOCUS_BORDER_COLOR;

	private static readonly string MARGIN_NO_FOCUS_BORDER_COLOR;

	private static readonly string MARGIN_FONT;

	private static readonly string MARGIN_FONT_SIZE;

	private static readonly string MARGIN_FONT_STYLE;

	private static readonly string MARGIN_LINE_NUMBERS;

	private static readonly string MARGIN_HIGHLIGHT_CURRENT_LINE;

	private static readonly string MARGIN_CLICK_ACTION;

	private static readonly string MARGIN_SHIFT_CLICK_ACTION;

	private static readonly string MARGIN_CONTROL_CLICK_ACTION;

	private static readonly string MARGIN_ALT_CLICK_ACTION;

	private static readonly string COMMENT_FOREGROUND_COLOR;

	private static readonly string COMMENT_BACKGROUND_COLOR;

	private static readonly string COMMENT_FONT_STYLE;

	private static readonly string ERROR_FOREGROUND_COLOR;

	private static readonly string ERROR_BACKGROUND_COLOR;

	private static readonly string ERROR_FONT_STYLE;

	private static readonly string ENABLE_INLINE_MONITORING;

	private static readonly string MONITORING_FOREGROUND_COLOR;

	private static readonly string MONITORING_BACKGROUND_COLOR;

	private static readonly string MONITORING_FLOAT_PRECISION;

	private static readonly string MONITORING_STRING_LENGTH;

	private static readonly string FLOW_CONTROL_FOREGROUND_COLOR;

	private static readonly string FLOW_CONTROL_BACKGROUND_COLOR;

	private static readonly string BOOLEAN_FOREGROUND_COLOR;

	private static readonly string BOOLEAN_BACKGROUND_COLOR;

	private static readonly string BOOLEAN_FONT_STYLE;

	private static readonly string STRAIGHT_CONNECTIONS;

	private static readonly string NETWORKS_LINEBREAKS_LD;

	private static readonly string NETWORKS_LINEBREAKS_FBD;

	private static readonly string SHOW_NETWORK_TITLE;

	private static readonly string SHOW_NETWORK_COMMENT;

	private static readonly string SHOW_OPERAND_COMMENT;

	private static readonly string SHOW_SYMBOL_ADDRESS;

	private static readonly string SHOW_SYMBOL_COMMENT;

	private static readonly string SHOW_BOX_ICON;

	private static readonly string FIXED_SIZE_OPERAND;

	private static readonly string OPERAND_WIDTH;

	private static readonly string OPERAND_HEIGHT;

	private static readonly string OPERAND_COMMENT_HEIGHT;

	private static readonly string SYMBOL_COMMENT_HEIGHT;

	private static readonly string EMPTY_FB_PINS;

	private static readonly string PLACEHOLDER_OPERAND;

	private static readonly string DEFAULT_FBD_CONTENT;

	private static readonly string DEFAULT_LD_CONTENT;

	private static readonly string DEFAULT_IL_CONTENT;

	private static readonly string AFTER_INSERTION_SELECT_FBD;

	private static readonly string AFTER_INSERTION_SELECT_LD;

	private static readonly string AFTER_INSERTION_SELECT_IL;

	private static readonly string PRINT_FIT_METHOD;

	private static readonly string PRINT_AVOID_ELEMENTS_CUT;

	private static readonly string PRINT_MARK_CONNECTIONS;

	private static readonly string SHOW_NETWORK_SEPARATORS;

	private static readonly string ENABLE_IL;

	public static readonly string IEC_TEXTEDIT_SUB_KEY;

	public static readonly string NWL_SUB_KEY;

	public static readonly string SAFEFBD_SUB_KEY;

	private static readonly TypeConverter FONT_STYLE_CONVERTER;

	private static readonly TypeConverter COLOR_CONVERTER;

	private static readonly TypeConverter CLICK_ACTION_CONVERTER;

	public static IAdapterOptions Singleton
	{
		get
		{
			if (_instance == null)
			{
				_instance = new Options();
			}
			return _instance;
		}
	}

	private static IOptionKey IECTextEditOptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(IEC_TEXTEDIT_SUB_KEY);

	private static IOptionKey NWLOptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(NWL_SUB_KEY);

	public bool EnableIL
	{
		get
		{
			if (NWLOptionKey.HasValue(ENABLE_IL, typeof(bool)))
			{
				return (bool)NWLOptionKey[ENABLE_IL];
			}
			return false;
		}
		set
		{
			NWLOptionKey[ENABLE_IL] = value;
		}
	}

	public string Font
	{
		get
		{
			if (NWLOptionKey.HasValue(FONT, typeof(string)))
			{
				return (string)NWLOptionKey[FONT];
			}
			return FontFamily.GenericMonospace.Name;
		}
		set
		{
			NWLOptionKey[FONT] = value;
		}
	}

	public float FontSize
	{
		get
		{
			if (NWLOptionKey.HasValue(FONT_SIZE, typeof(float)))
			{
				return (float)NWLOptionKey[FONT_SIZE];
			}
			return 9f;
		}
		set
		{
			NWLOptionKey[FONT_SIZE] = value;
		}
	}

	public bool LineHighlight
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(LINE_HIGHLIGHT, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[LINE_HIGHLIGHT];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[LINE_HIGHLIGHT] = value;
		}
	}

	public Color LineHighlightColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(LINE_HIGHLIGHT_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[LINE_HIGHLIGHT_COLOR]);
			}
			return Color.LightYellow;
		}
		set
		{
			IECTextEditOptionKey[LINE_HIGHLIGHT_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color MarginBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_BACKGROUND_COLOR]);
			}
			return Color.White;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color MarginForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_FOREGROUND_COLOR]);
			}
			return Color.SteelBlue;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color MarginHighlightColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_HIGHLIGHT_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_HIGHLIGHT_COLOR]);
			}
			return Color.Firebrick;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_HIGHLIGHT_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color MarginFocusBorderColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_FOCUS_BORDER_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_FOCUS_BORDER_COLOR]);
			}
			return Color.Teal;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_FOCUS_BORDER_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color MarginNoFocusBorderColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_NO_FOCUS_BORDER_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_NO_FOCUS_BORDER_COLOR]);
			}
			return Color.LightGray;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_NO_FOCUS_BORDER_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public string MarginFont
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_FONT, typeof(string)))
			{
				return (string)IECTextEditOptionKey[MARGIN_FONT];
			}
			return FontFamily.GenericMonospace.Name;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_FONT] = value;
		}
	}

	public float MarginFontSize
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_FONT_SIZE, typeof(float)))
			{
				return (float)IECTextEditOptionKey[MARGIN_FONT_SIZE];
			}
			return 8.25f;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_FONT_SIZE] = value;
		}
	}

	public FontStyle MarginFontStyle
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_FONT_STYLE, typeof(string)))
			{
				return (FontStyle)FONT_STYLE_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_FONT_STYLE]);
			}
			return FontStyle.Regular;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_FONT_STYLE] = FONT_STYLE_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public bool MarginLineNumbers
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_LINE_NUMBERS, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[MARGIN_LINE_NUMBERS];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_LINE_NUMBERS] = value;
		}
	}

	public bool MarginHighlightCurrentLine
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_HIGHLIGHT_CURRENT_LINE, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[MARGIN_HIGHLIGHT_CURRENT_LINE];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_HIGHLIGHT_CURRENT_LINE] = value;
		}
	}

	public ClickAction MarginClickAction
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_CLICK_ACTION, typeof(string)))
			{
				return (ClickAction)CLICK_ACTION_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_CLICK_ACTION]);
			}
			return ClickAction.ToggleFold;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_CLICK_ACTION] = CLICK_ACTION_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public ClickAction MarginShiftClickAction
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_SHIFT_CLICK_ACTION, typeof(string)))
			{
				return (ClickAction)CLICK_ACTION_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_SHIFT_CLICK_ACTION]);
			}
			return ClickAction.SelectFold;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_SHIFT_CLICK_ACTION] = CLICK_ACTION_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public ClickAction MarginControlClickAction
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_CONTROL_CLICK_ACTION, typeof(string)))
			{
				return (ClickAction)CLICK_ACTION_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_CONTROL_CLICK_ACTION]);
			}
			return ClickAction.ToggleFoldFully;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_CONTROL_CLICK_ACTION] = CLICK_ACTION_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public ClickAction MarginAltClickAction
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(MARGIN_ALT_CLICK_ACTION, typeof(string)))
			{
				return (ClickAction)CLICK_ACTION_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[MARGIN_ALT_CLICK_ACTION]);
			}
			return ClickAction.None;
		}
		set
		{
			IECTextEditOptionKey[MARGIN_ALT_CLICK_ACTION] = CLICK_ACTION_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color CommentForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(COMMENT_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[COMMENT_FOREGROUND_COLOR]);
			}
			return Color.Teal;
		}
		set
		{
			IECTextEditOptionKey[COMMENT_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color CommentBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(COMMENT_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[COMMENT_BACKGROUND_COLOR]);
			}
			return Color.White;
		}
		set
		{
			IECTextEditOptionKey[COMMENT_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public bool CommentHasBackgroundColor => IECTextEditOptionKey.HasValue(COMMENT_BACKGROUND_COLOR, typeof(string));

	public FontStyle CommentFontStyle
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(COMMENT_FONT_STYLE, typeof(string)))
			{
				return (FontStyle)FONT_STYLE_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[COMMENT_FONT_STYLE]);
			}
			return FontStyle.Italic;
		}
		set
		{
			IECTextEditOptionKey[COMMENT_FONT_STYLE] = FONT_STYLE_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color ErrorForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(ERROR_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[ERROR_FOREGROUND_COLOR]);
			}
			return Color.Red;
		}
		set
		{
			IECTextEditOptionKey[ERROR_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color ErrorBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(ERROR_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[ERROR_BACKGROUND_COLOR]);
			}
			return Color.White;
		}
		set
		{
			IECTextEditOptionKey[ERROR_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public FontStyle ErrorFontStyle
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(ERROR_FONT_STYLE, typeof(string)))
			{
				return (FontStyle)FONT_STYLE_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[ERROR_FONT_STYLE]);
			}
			return FontStyle.Underline;
		}
		set
		{
			IECTextEditOptionKey[ERROR_FONT_STYLE] = FONT_STYLE_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public bool EnableInlineMonitoring
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(ENABLE_INLINE_MONITORING, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[ENABLE_INLINE_MONITORING];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[ENABLE_INLINE_MONITORING] = value;
		}
	}

	public Color MonitoringForegroundColor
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

	public Color MonitoringBackgroundColor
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

	public int MonitoringFloatPrecision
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

	public int MonitoringStringLength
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

	public Color FlowControlForegroundColor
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

	public Color FlowControlBackgroundColor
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

	public Color BooleanForegroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(BOOLEAN_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[BOOLEAN_FOREGROUND_COLOR]);
			}
			return Color.Olive;
		}
		set
		{
			IECTextEditOptionKey[BOOLEAN_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public Color BooleanBackgroundColor
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(BOOLEAN_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[BOOLEAN_BACKGROUND_COLOR]);
			}
			return Color.White;
		}
		set
		{
			IECTextEditOptionKey[BOOLEAN_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public FontStyle BooleanFontStyle
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(BOOLEAN_FONT_STYLE, typeof(string)))
			{
				return (FontStyle)FONT_STYLE_CONVERTER.ConvertFromInvariantString((string)IECTextEditOptionKey[BOOLEAN_FONT_STYLE]);
			}
			return FontStyle.Regular;
		}
		set
		{
			IECTextEditOptionKey[BOOLEAN_FONT_STYLE] = FONT_STYLE_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public bool DisplayStraightConnections
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(STRAIGHT_CONNECTIONS, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[STRAIGHT_CONNECTIONS];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[STRAIGHT_CONNECTIONS] = value;
		}
	}

	public bool NetworkLinebreaksLD
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(NETWORKS_LINEBREAKS_LD, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[NETWORKS_LINEBREAKS_LD];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[NETWORKS_LINEBREAKS_LD] = value;
		}
	}

	public bool NetworkLinebreaksFBD
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(NETWORKS_LINEBREAKS_FBD, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[NETWORKS_LINEBREAKS_FBD];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[NETWORKS_LINEBREAKS_FBD] = value;
		}
	}

	public bool ShowNetworkTitle
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_NETWORK_TITLE, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_NETWORK_TITLE];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[SHOW_NETWORK_TITLE] = value;
		}
	}

	public bool ShowNetworkComment
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_NETWORK_COMMENT, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_NETWORK_COMMENT];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[SHOW_NETWORK_COMMENT] = value;
		}
	}

	public bool ShowOperandComment
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_OPERAND_COMMENT, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_OPERAND_COMMENT];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[SHOW_OPERAND_COMMENT] = value;
		}
	}

	public bool ShowSymbolAddress
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_SYMBOL_ADDRESS, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_SYMBOL_ADDRESS];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[SHOW_SYMBOL_ADDRESS] = value;
		}
	}

	public bool ShowSymbolComment
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_SYMBOL_COMMENT, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_SYMBOL_COMMENT];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[SHOW_SYMBOL_COMMENT] = value;
		}
	}

	public bool FixedSizeOperand
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(FIXED_SIZE_OPERAND, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[FIXED_SIZE_OPERAND];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[FIXED_SIZE_OPERAND] = value;
		}
	}

	public int OperandWidth
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(OPERAND_WIDTH, typeof(int)))
			{
				return (int)IECTextEditOptionKey[OPERAND_WIDTH];
			}
			return 23;
		}
		set
		{
			IECTextEditOptionKey[OPERAND_WIDTH] = value;
		}
	}

	public int OperandHeight
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(OPERAND_HEIGHT, typeof(int)))
			{
				return (int)IECTextEditOptionKey[OPERAND_HEIGHT];
			}
			return 1;
		}
		set
		{
			IECTextEditOptionKey[OPERAND_HEIGHT] = value;
		}
	}

	public int OperandCommentHeight
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(OPERAND_COMMENT_HEIGHT, typeof(int)))
			{
				return (int)IECTextEditOptionKey[OPERAND_COMMENT_HEIGHT];
			}
			return 1;
		}
		set
		{
			IECTextEditOptionKey[OPERAND_COMMENT_HEIGHT] = value;
		}
	}

	public int SymbolCommentHeight
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SYMBOL_COMMENT_HEIGHT, typeof(int)))
			{
				return (int)IECTextEditOptionKey[SYMBOL_COMMENT_HEIGHT];
			}
			return 1;
		}
		set
		{
			IECTextEditOptionKey[SYMBOL_COMMENT_HEIGHT] = value;
		}
	}

	public bool ShowBoxIcon
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(SHOW_BOX_ICON, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[SHOW_BOX_ICON];
			}
			return true;
		}
		set
		{
			IECTextEditOptionKey[SHOW_BOX_ICON] = value;
		}
	}

	public bool EmptyFBPins
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(EMPTY_FB_PINS, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[EMPTY_FB_PINS];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[EMPTY_FB_PINS] = value;
		}
	}

	public bool PlaceholderOperand
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(PLACEHOLDER_OPERAND, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[PLACEHOLDER_OPERAND];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[PLACEHOLDER_OPERAND] = value;
		}
	}

	public int DefaultFBDNetworkContent
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(DEFAULT_FBD_CONTENT, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[DEFAULT_FBD_CONTENT] <= 2)
				{
					return (int)IECTextEditOptionKey[DEFAULT_FBD_CONTENT];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[DEFAULT_FBD_CONTENT] = ((value <= 2) ? value : 0);
		}
	}

	public int DefaultLDNetworkContent
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(DEFAULT_LD_CONTENT, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[DEFAULT_LD_CONTENT] <= 2)
				{
					return (int)IECTextEditOptionKey[DEFAULT_LD_CONTENT];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[DEFAULT_LD_CONTENT] = ((value <= 2) ? value : 0);
		}
	}

	public int DefaultILNetworkContent
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(DEFAULT_IL_CONTENT, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[DEFAULT_IL_CONTENT] <= 2)
				{
					return (int)IECTextEditOptionKey[DEFAULT_IL_CONTENT];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[DEFAULT_IL_CONTENT] = ((value <= 2) ? value : 0);
		}
	}

	public int AfterInsertionSelectFBD
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(AFTER_INSERTION_SELECT_FBD, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_FBD] <= 1)
				{
					return (int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_FBD];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[AFTER_INSERTION_SELECT_FBD] = ((value <= 1) ? value : 0);
		}
	}

	public int AfterInsertionSelectLD
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(AFTER_INSERTION_SELECT_LD, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_LD] <= 1)
				{
					return (int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_LD];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[AFTER_INSERTION_SELECT_LD] = ((value <= 1) ? value : 0);
		}
	}

	public int AfterInsertionSelectIL
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(AFTER_INSERTION_SELECT_IL, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_IL] <= 1)
				{
					return (int)IECTextEditOptionKey[AFTER_INSERTION_SELECT_IL];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[AFTER_INSERTION_SELECT_IL] = ((value <= 1) ? value : 0);
		}
	}

	public int PrintFitMethod
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(PRINT_FIT_METHOD, typeof(int)))
			{
				if ((int)IECTextEditOptionKey[PRINT_FIT_METHOD] <= 1)
				{
					return (int)IECTextEditOptionKey[PRINT_FIT_METHOD];
				}
				return 0;
			}
			return 0;
		}
		set
		{
			IECTextEditOptionKey[PRINT_FIT_METHOD] = ((value <= 1) ? value : 0);
		}
	}

	public bool PrintAvoidElementsCut
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(PRINT_AVOID_ELEMENTS_CUT, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[PRINT_AVOID_ELEMENTS_CUT];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[PRINT_AVOID_ELEMENTS_CUT] = value;
		}
	}

	public bool PrintMarkConnections
	{
		get
		{
			if (IECTextEditOptionKey.HasValue(PRINT_MARK_CONNECTIONS, typeof(bool)))
			{
				return (bool)IECTextEditOptionKey[PRINT_MARK_CONNECTIONS];
			}
			return false;
		}
		set
		{
			IECTextEditOptionKey[PRINT_MARK_CONNECTIONS] = value;
		}
	}

	public bool ShowNetworkSeparators
	{
		get
		{
			if (NWLOptionKey.HasValue(SHOW_NETWORK_SEPARATORS, typeof(bool)))
			{
				return (bool)NWLOptionKey[SHOW_NETWORK_SEPARATORS];
			}
			return true;
		}
		set
		{
			NWLOptionKey[SHOW_NETWORK_SEPARATORS] = value;
		}
	}

	static Options()
	{
		_instance = null;
		FONT = "Font";
		FONT_SIZE = "FontSize";
		LINE_HIGHLIGHT = "LineHighlight";
		LINE_HIGHLIGHT_COLOR = "LineHighlightColor";
		MARGIN_BACKGROUND_COLOR = "MarginBackgroundColor";
		MARGIN_FOREGROUND_COLOR = "MarginForegroundColor";
		MARGIN_HIGHLIGHT_COLOR = "MarginHighlightColor";
		MARGIN_FOCUS_BORDER_COLOR = "MarginFocusBorderColor";
		MARGIN_NO_FOCUS_BORDER_COLOR = "MarginNoFocusBorderColor";
		MARGIN_FONT = "MarginFont";
		MARGIN_FONT_SIZE = "MarginFontSize";
		MARGIN_FONT_STYLE = "MarginFontStyle";
		MARGIN_LINE_NUMBERS = "MarginLineNumbers";
		MARGIN_HIGHLIGHT_CURRENT_LINE = "MarginHighlightCurrentLine";
		MARGIN_CLICK_ACTION = "MarginClickAction";
		MARGIN_SHIFT_CLICK_ACTION = "MarginShiftClickAction";
		MARGIN_CONTROL_CLICK_ACTION = "MarginControlClickAction";
		MARGIN_ALT_CLICK_ACTION = "MarginAltClickAction";
		COMMENT_FOREGROUND_COLOR = "CommentForegroundColor";
		COMMENT_BACKGROUND_COLOR = "CommentBackgroundColor";
		COMMENT_FONT_STYLE = "CommentFontStyle";
		ERROR_FOREGROUND_COLOR = "ErrorForegroundColor";
		ERROR_BACKGROUND_COLOR = "ErrorBackgroundColor";
		ERROR_FONT_STYLE = "ErrorFontStyle";
		ENABLE_INLINE_MONITORING = "EnableInlineMonitoring";
		MONITORING_FOREGROUND_COLOR = "MonitoringForegroundColor";
		MONITORING_BACKGROUND_COLOR = "MonitoringBackgroundColor";
		MONITORING_FLOAT_PRECISION = "MonitoringFloatPrecision";
		MONITORING_STRING_LENGTH = "MonitoringStringLength";
		FLOW_CONTROL_FOREGROUND_COLOR = "FlowControlForegroundColor";
		FLOW_CONTROL_BACKGROUND_COLOR = "FlowControlBackgroundColor";
		BOOLEAN_FOREGROUND_COLOR = "BooleanForegroundColor";
		BOOLEAN_BACKGROUND_COLOR = "BooleanBackgroundColor";
		BOOLEAN_FONT_STYLE = "BooleanFontStyle";
		STRAIGHT_CONNECTIONS = "StraightConnections";
		NETWORKS_LINEBREAKS_LD = "NetworkLinebreaksLD";
		NETWORKS_LINEBREAKS_FBD = "NetworkLinebreaksFBD";
		SHOW_NETWORK_TITLE = "ShowNetworkTitle";
		SHOW_NETWORK_COMMENT = "ShowNetworkComment";
		SHOW_OPERAND_COMMENT = "ShowOperandComment";
		SHOW_SYMBOL_ADDRESS = "ShowSymbolAddress";
		SHOW_SYMBOL_COMMENT = "ShowSymbolComment";
		SHOW_BOX_ICON = "ShowBoxIcon";
		FIXED_SIZE_OPERAND = "FixedSizeOperand";
		OPERAND_WIDTH = "OperandWidth";
		OPERAND_HEIGHT = "OperandHeight";
		OPERAND_COMMENT_HEIGHT = "OperandCommentHeight";
		SYMBOL_COMMENT_HEIGHT = "SymbolCommentHeight";
		EMPTY_FB_PINS = "EmptyFBPins";
		PLACEHOLDER_OPERAND = "PlaceholderOperand";
		DEFAULT_FBD_CONTENT = "DefaultFBDContent";
		DEFAULT_LD_CONTENT = "DefaultLDContent";
		DEFAULT_IL_CONTENT = "DefaultILContent";
		AFTER_INSERTION_SELECT_FBD = "AfterInsertionSelectFBD";
		AFTER_INSERTION_SELECT_LD = "AfterInsertionSelectLD";
		AFTER_INSERTION_SELECT_IL = "AfterInsertionSelectIL";
		PRINT_FIT_METHOD = "PrintFitMethod";
		PRINT_AVOID_ELEMENTS_CUT = "PrintAvoidElementsCut";
		PRINT_MARK_CONNECTIONS = "PrintMarkConnections";
		SHOW_NETWORK_SEPARATORS = "ShowNetworkSeparators";
		ENABLE_IL = "EnableIL";
		IEC_TEXTEDIT_SUB_KEY = "{E364D5B6-081C-495e-B183-7B798ACF5144}";
		NWL_SUB_KEY = "{290A2CC1-D3C0-4932-AA7B-E33E0DEC7058}";
		SAFEFBD_SUB_KEY = "{DDF4BAF6-E7C4-4a4f-8718-0E79815D1636}";
		FONT_STYLE_CONVERTER = TypeDescriptor.GetConverter(typeof(FontStyle));
		COLOR_CONVERTER = TypeDescriptor.GetConverter(typeof(Color));
		CLICK_ACTION_CONVERTER = TypeDescriptor.GetConverter(typeof(ClickAction));
	}
}
