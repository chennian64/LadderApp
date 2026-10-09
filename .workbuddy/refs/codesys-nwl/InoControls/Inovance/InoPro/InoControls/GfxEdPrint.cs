using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GfxEdPrint
{
	private Rectangle _bounds = Rectangle.Empty;

	private GfxEdControl _control;

	private int _nColumnPages = -1;

	private Rectangle _walkingRect = Rectangle.Empty;

	public GfxEdPrint(GfxEdControl control)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_control = control;
	}

	private static void CalculateBounds(GfxCellCollection cells, ref Point ptLeftTop, ref Point ptRightBottom)
	{
		foreach (GfxCell cell in cells)
		{
			if (cell.Visible)
			{
				Rectangle absoluteBounds = cell.AbsoluteBounds;
				ptLeftTop.X = Math.Min(ptLeftTop.X, absoluteBounds.Left);
				ptLeftTop.Y = Math.Min(ptLeftTop.Y, absoluteBounds.Top);
				ptRightBottom.X = Math.Max(ptRightBottom.X, absoluteBounds.Right);
				ptRightBottom.Y = Math.Max(ptRightBottom.Y, absoluteBounds.Bottom);
				CalculateBounds(cell.Cells, ref ptLeftTop, ref ptRightBottom);
			}
		}
	}

	public void GetPageCount(Rectangle firstPageRect, Rectangle subsequentPageRect, out int nHorzPages, out int nVertPages)
	{
		Point ptLeftTop = new Point(int.MaxValue, int.MaxValue);
		Point ptRightBottom = new Point(int.MinValue, int.MinValue);
		CalculateBounds(_control.Cells, ref ptLeftTop, ref ptRightBottom);
		nHorzPages = (ptRightBottom.X - ptLeftTop.X) / firstPageRect.Width + 1;
		nVertPages = (ptRightBottom.Y - ptLeftTop.Y - firstPageRect.Height) / subsequentPageRect.Height + 2;
	}

	private void InitializeMembers(int nPageWidth)
	{
		Point ptLeftTop = new Point(int.MaxValue, int.MaxValue);
		Point ptRightBottom = new Point(int.MinValue, int.MinValue);
		CalculateBounds(_control.Cells, ref ptLeftTop, ref ptRightBottom);
		_bounds = new Rectangle(ptLeftTop.X, ptLeftTop.Y, ptRightBottom.X - ptLeftTop.X, ptRightBottom.Y - ptLeftTop.Y);
		_nColumnPages = _bounds.Width / nPageWidth + 1;
	}

	public bool PrintPage(Graphics g, Rectangle pageRect, out int consumedHeight)
	{
		return PrintPage(g, pageRect, 1f, out consumedHeight);
	}

	public bool PrintPage(Graphics g, Rectangle pageRect, float scaleFactor, out int nConsumedHeight)
	{
		if (_bounds == Rectangle.Empty)
		{
			InitializeMembers(pageRect.Width);
		}
		if (_walkingRect == Rectangle.Empty)
		{
			_walkingRect = new Rectangle(0, 0, pageRect.Width, pageRect.Height);
		}
		else if (_walkingRect.Height < 0)
		{
			_walkingRect.Height = pageRect.Height;
		}
		g.TranslateTransform(pageRect.X - _walkingRect.X, pageRect.Y - _walkingRect.Y);
		g.SetClip(_walkingRect);
		g.ScaleTransform(scaleFactor, scaleFactor);
		PaintEventArgs e = new PaintEventArgs(g, _walkingRect);
		_control.Print(e);
		_walkingRect = new Rectangle(_walkingRect.Right, _walkingRect.Top, pageRect.Width, _walkingRect.Height);
		if (_bounds.IntersectsWith(_walkingRect))
		{
			nConsumedHeight = pageRect.Height;
			return true;
		}
		_walkingRect = new Rectangle(_bounds.X, _walkingRect.Bottom, pageRect.Width, 200);
		if (_bounds.IntersectsWith(_walkingRect))
		{
			_walkingRect.Height = -1;
			nConsumedHeight = pageRect.Height;
			return true;
		}
		nConsumedHeight = pageRect.Height;
		return false;
	}
}
