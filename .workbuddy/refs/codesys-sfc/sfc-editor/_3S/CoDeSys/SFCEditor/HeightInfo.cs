using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

public class HeightInfo
{
	private Rectangle _rect;

	private Point _p;

	public Rectangle Rectangle => _rect;

	public Point Point => _p;

	public HeightInfo(Rectangle rect, Point p)
	{
		_rect = rect;
		_p = p;
	}
}
