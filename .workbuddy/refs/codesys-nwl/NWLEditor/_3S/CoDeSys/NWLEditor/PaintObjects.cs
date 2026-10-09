using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class PaintObjects
{
	private static LDictionary<Color, Brush> s_Brushes = new LDictionary<Color, Brush>();

	private static LDictionary<Color, Pen> s_Pens = new LDictionary<Color, Pen>();

	private static LDictionary<Color, Pen> s_ThickPens = new LDictionary<Color, Pen>();

	private static LDictionary<Color, Pen> s_MediumPens = new LDictionary<Color, Pen>();

	public static Brush GetBrush(Color color)
	{
		if (!s_Brushes.TryGetValue(color, out var value))
		{
			s_Brushes.Add(color, value = new SolidBrush(color));
		}
		return value;
	}

	public static Pen GetAnyPen(Color color, int iWidth)
	{
		return iWidth switch
		{
			1 => GetPen(color), 
			3 => GetThickPen(color), 
			_ => GetMediumPen(color), 
		};
	}

	public static Pen GetPen(Color color)
	{
		if (!s_Pens.TryGetValue(color, out var value))
		{
			s_Pens.Add(color, value = new Pen(color));
		}
		return value;
	}

	public static Pen GetThickPen(Color color)
	{
		if (!s_ThickPens.TryGetValue(color, out var value))
		{
			s_ThickPens.Add(color, value = new Pen(color, 3f));
		}
		return value;
	}

	public static Pen GetMediumPen(Color color)
	{
		if (!s_MediumPens.TryGetValue(color, out var value))
		{
			s_MediumPens.Add(color, value = new Pen(color, 2f));
		}
		return value;
	}
}
