using System.Collections;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColorComparer : IComparer
{
	public int Compare(object x, object y)
	{
		Color color;
		Color color2;
		if (x is Color && y is Color)
		{
			color = (Color)x;
			color2 = (Color)y;
		}
		else
		{
			KnownColor color3 = (KnownColor)y;
			color = Color.FromKnownColor((KnownColor)x);
			color2 = Color.FromKnownColor(color3);
		}
		float hue = color.GetHue();
		float hue2 = color2.GetHue();
		float saturation = color.GetSaturation();
		float saturation2 = color2.GetSaturation();
		float brightness = color.GetBrightness();
		float brightness2 = color2.GetBrightness();
		if (hue != hue2)
		{
			return hue.CompareTo(hue2);
		}
		if (saturation == saturation2)
		{
			return brightness.CompareTo(brightness2);
		}
		return saturation.CompareTo(saturation2);
	}
}
