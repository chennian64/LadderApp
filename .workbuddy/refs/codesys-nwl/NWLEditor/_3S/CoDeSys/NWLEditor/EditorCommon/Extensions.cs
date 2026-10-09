using System.Drawing;

namespace _3S.CoDeSys.NWLEditor.EditorCommon;

public static class Extensions
{
	public static Rectangle Scale(this Rectangle rect, float factor)
	{
		return new Rectangle(rect.Location.Scale(factor), rect.Size.Scale(factor));
	}

	public static Size Scale(this Size size, float factor)
	{
		return new Size((int)((float)size.Width * factor), (int)((float)size.Height * factor));
	}

	public static Point Scale(this Point point, float factor)
	{
		return new Point((int)((float)point.X * factor), (int)((float)point.Y * factor));
	}
}
