using System;
using System.Drawing;
using System.Globalization;
using System.Windows.Forms;

namespace AM600.ControlContrib;

internal class HexadecimalValue : IValueFormatter
{
	private TextFormatFlags _textFormatFlags = TextFormatFlags.HorizontalCenter | TextFormatFlags.SingleLine | TextFormatFlags.NoPadding;

	public virtual int MaxFieldLength => string.Format(CultureInfo.InvariantCulture, "{0:x}", new object[1] { int.MaxValue }).Length - 1;

	public virtual string RegExString => "[0-9a-fA-F]";

	public virtual Size GetCharacterSize(Graphics g, Font font, CharacterCasing casing)
	{
		Size result = new Size(0, 0);
		if (casing == CharacterCasing.Lower)
		{
			for (char c = 'a'; c <= 'f'; c = (char)(c + 1))
			{
				Size size = TextRenderer.MeasureText(g, new string(c, 10), font, new Size(0, 0), _textFormatFlags);
				size.Width = (int)Math.Ceiling((double)size.Width / 10.0);
				if (size.Width > result.Width)
				{
					result.Width = size.Width;
				}
				if (size.Height > result.Height)
				{
					result.Height = size.Height;
				}
			}
		}
		else
		{
			for (char c2 = 'A'; c2 <= 'F'; c2 = (char)(c2 + 1))
			{
				Size size2 = TextRenderer.MeasureText(g, new string(c2, 10), font, new Size(0, 0), _textFormatFlags);
				size2.Width = (int)Math.Ceiling((double)size2.Width / 10.0);
				if (size2.Width > result.Width)
				{
					result.Width = size2.Width;
				}
				if (size2.Height > result.Height)
				{
					result.Height = size2.Height;
				}
			}
		}
		for (char c3 = '0'; c3 <= '9'; c3 = (char)(c3 + 1))
		{
			Size size3 = TextRenderer.MeasureText(g, new string(c3, 10), font, new Size(0, 0), _textFormatFlags);
			size3.Width = (int)Math.Ceiling((double)size3.Width / 10.0);
			if (size3.Width > result.Width)
			{
				result.Width = size3.Width;
			}
			if (size3.Height > result.Height)
			{
				result.Height = size3.Height;
			}
		}
		return result;
	}

	public virtual bool IsValidKey(KeyEventArgs e)
	{
		if ((e.KeyCode < Keys.A || e.KeyCode > Keys.F) && (e.KeyCode < Keys.NumPad0 || e.KeyCode > Keys.NumPad9) && (e.KeyCode < Keys.D0 || e.KeyCode > Keys.D9))
		{
			return false;
		}
		return true;
	}

	public virtual int MaxValue(int fieldLength)
	{
		int result = 0;
		fieldLength = Math.Min(fieldLength, MaxFieldLength);
		if (int.TryParse(new string('f', fieldLength), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out result))
		{
			return result;
		}
		return 0;
	}

	public virtual int Value(string text)
	{
		if (text == null)
		{
			return 0;
		}
		int result = 0;
		if (int.TryParse(text, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out result))
		{
			return result;
		}
		return 0;
	}

	public virtual string ValueText(int value, CharacterCasing casing)
	{
		if (casing == CharacterCasing.Upper)
		{
			return string.Format(CultureInfo.InvariantCulture, "{0:X}", new object[1] { value });
		}
		return string.Format(CultureInfo.InvariantCulture, "{0:x}", new object[1] { value });
	}
}
