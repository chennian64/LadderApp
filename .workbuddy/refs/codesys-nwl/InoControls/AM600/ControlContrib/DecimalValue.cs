using System;
using System.Drawing;
using System.Globalization;
using System.Windows.Forms;

namespace AM600.ControlContrib;

internal class DecimalValue : IValueFormatter
{
	private TextFormatFlags _textFormatFlags = TextFormatFlags.HorizontalCenter | TextFormatFlags.SingleLine | TextFormatFlags.NoPadding;

	public virtual int MaxFieldLength => string.Format(CultureInfo.InvariantCulture, "{0:d}", new object[1] { int.MaxValue }).Length - 1;

	public virtual string RegExString => "[0-9]";

	public virtual Size GetCharacterSize(Graphics g, Font font, CharacterCasing casing)
	{
		Size result = new Size(0, 0);
		for (char c = '0'; c <= '9'; c = (char)(c + 1))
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
		return result;
	}

	public virtual bool IsValidKey(KeyEventArgs e)
	{
		if ((e.KeyCode < Keys.NumPad0 || e.KeyCode > Keys.NumPad9) && (e.KeyCode < Keys.D0 || e.KeyCode > Keys.D9))
		{
			return false;
		}
		return true;
	}

	public virtual int MaxValue(int fieldLength)
	{
		int result = 0;
		fieldLength = Math.Min(fieldLength, MaxFieldLength);
		if (int.TryParse(new string('9', fieldLength), NumberStyles.Integer, CultureInfo.InvariantCulture, out result))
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
		if (int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out result))
		{
			return result;
		}
		return 0;
	}

	public virtual string ValueText(int value, CharacterCasing casing)
	{
		return value.ToString(CultureInfo.InvariantCulture);
	}
}
