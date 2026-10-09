using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class QuickTipParameterCell
{
	public FontStyle FontStyle { get; private set; }

	internal int Height { get; set; }

	internal Rectangle LayoutRectangle => new Rectangle(X, Y, Width, Height);

	public string Text { get; private set; }

	internal int Width { get; set; }

	internal int X { get; set; }

	internal int Y { get; set; }

	public QuickTipParameterCell(string text, FontStyle fontStyle)
	{
		if (text == null)
		{
			throw new ArgumentNullException("text");
		}
		Text = text;
		FontStyle = fontStyle;
	}

	public override bool Equals(object obj)
	{
		if (!(obj is QuickTipParameterCell quickTipParameterCell))
		{
			return false;
		}
		if (Text != quickTipParameterCell.Text)
		{
			return false;
		}
		if (FontStyle != quickTipParameterCell.FontStyle)
		{
			return false;
		}
		return true;
	}

	public override int GetHashCode()
	{
		return Text.GetHashCode() ^ FontStyle.GetHashCode();
	}
}
