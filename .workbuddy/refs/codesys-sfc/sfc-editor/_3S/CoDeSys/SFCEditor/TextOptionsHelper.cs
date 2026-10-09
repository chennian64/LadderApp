using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class TextOptionsHelper
{
	private static readonly string FONT;

	private static readonly string FONT_SIZE;

	private static readonly string BOOLEAN_FOREGROUND_COLOR;

	private static readonly string BOOLEAN_BACKGROUND_COLOR;

	private static readonly string BOOLEAN_FONT_STYLE;

	public static readonly string SUB_KEY;

	public static readonly string SFC_SUB_KEY;

	private static readonly TypeConverter FONT_STYLE_CONVERTER;

	private static readonly TypeConverter COLOR_CONVERTER;

	public static string Font
	{
		get
		{
			if (SFCOptionKey.HasValue(FONT, typeof(string)))
			{
				return (string)SFCOptionKey[FONT];
			}
			return FontFamily.GenericMonospace.Name;
		}
		set
		{
			SFCOptionKey[FONT] = value;
		}
	}

	public static float FontSize
	{
		get
		{
			if (SFCOptionKey.HasValue(FONT_SIZE, typeof(float)))
			{
				return (float)SFCOptionKey[FONT_SIZE];
			}
			return 9f;
		}
		set
		{
			SFCOptionKey[FONT_SIZE] = value;
		}
	}

	public static Color BooleanForegroundColor
	{
		get
		{
			if (OptionKey.HasValue(BOOLEAN_FOREGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)OptionKey[BOOLEAN_FOREGROUND_COLOR]);
			}
			return Color.Olive;
		}
		set
		{
			OptionKey[BOOLEAN_FOREGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static Color BooleanBackgroundColor
	{
		get
		{
			if (OptionKey.HasValue(BOOLEAN_BACKGROUND_COLOR, typeof(string)))
			{
				return (Color)COLOR_CONVERTER.ConvertFromInvariantString((string)OptionKey[BOOLEAN_BACKGROUND_COLOR]);
			}
			return Color.White;
		}
		set
		{
			OptionKey[BOOLEAN_BACKGROUND_COLOR] = COLOR_CONVERTER.ConvertToInvariantString(value);
		}
	}

	public static FontStyle BooleanFontStyle
	{
		get
		{
			if (OptionKey.HasValue(BOOLEAN_FONT_STYLE, typeof(string)))
			{
				return (FontStyle)FONT_STYLE_CONVERTER.ConvertFromInvariantString((string)OptionKey[BOOLEAN_FONT_STYLE]);
			}
			return FontStyle.Regular;
		}
		set
		{
			OptionKey[BOOLEAN_FONT_STYLE] = FONT_STYLE_CONVERTER.ConvertToInvariantString(value);
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	private static IOptionKey SFCOptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SFC_SUB_KEY);

	static TextOptionsHelper()
	{
		FONT = "Font";
		FONT_SIZE = "FontSize";
		BOOLEAN_FOREGROUND_COLOR = "BooleanForegroundColor";
		BOOLEAN_BACKGROUND_COLOR = "BooleanBackgroundColor";
		BOOLEAN_FONT_STYLE = "BooleanFontStyle";
		SUB_KEY = "{E364D5B6-081C-495e-B183-7B798ACF5144}";
		SFC_SUB_KEY = "{3B6C62ED-E490-4CF5-9B06-11A1DEE8E567}";
		FONT_STYLE_CONVERTER = TypeDescriptor.GetConverter(typeof(FontStyle));
		COLOR_CONVERTER = TypeDescriptor.GetConverter(typeof(Color));
	}
}
