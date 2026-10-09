#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

public class GfxEdPrintNWL
{
	private GfxEdControl _control;

	private Rectangle _walkingRect = Rectangle.Empty;

	private Rectangle _bounds = Rectangle.Empty;

	private int _nColumnPages = -1;

	public GfxEdPrintNWL(GfxEdControl control)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_control = control;
	}

	public void GetPageCount(Rectangle firstPageRect, Rectangle subsequentPageRect, out int nHorzPages, out int nVertPages)
	{
		Point ptLeftTop = new Point(int.MaxValue, int.MaxValue);
		Point ptRightBottom = new Point(int.MinValue, int.MinValue);
		CalculateBounds(_control.Cells, ref ptLeftTop, ref ptRightBottom);
		nHorzPages = (ptRightBottom.X - ptLeftTop.X) / firstPageRect.Width + 1;
		nVertPages = (ptRightBottom.Y - ptLeftTop.Y - firstPageRect.Height) / subsequentPageRect.Height + 2;
	}

	public bool PrintPage(Graphics g, Rectangle pageRect, out int consumedHeight)
	{
		return PrintPage(g, pageRect, 1f, out consumedHeight);
	}

	public bool PrintPage(Graphics g, Rectangle pageRect, float scaleFactor, out int nConsumedHeight)
	{
		if (_bounds == Rectangle.Empty)
		{
			InitializeMembers(pageRect.Width, scaleFactor);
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
		_walkingRect = new Rectangle(_walkingRect.Right, _walkingRect.Top, pageRect.Width, pageRect.Height);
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

	private void InitializeMembers(int nPageWidth, float scaleFactor)
	{
		Point ptLeftTop = new Point(int.MaxValue, int.MaxValue);
		Point ptRightBottom = new Point(int.MinValue, int.MinValue);
		CalculateBounds(_control.Cells, ref ptLeftTop, ref ptRightBottom);
		_bounds = new Rectangle(ptLeftTop.X, ptLeftTop.Y, ptRightBottom.X - ptLeftTop.X, ptRightBottom.Y - ptLeftTop.Y);
		_bounds.Width = (int)((float)_bounds.Width * scaleFactor);
		_bounds.Height = (int)((float)_bounds.Height * scaleFactor);
		_nColumnPages = _bounds.Width / nPageWidth + 1;
	}

	private Rectangle ApplyScaling(Rectangle rectOriginal, float scaleFactor)
	{
		Rectangle result = rectOriginal;
		if (scaleFactor != 1f)
		{
			result.Width = (int)((float)result.Width / scaleFactor);
			result.Height = (int)((float)result.Height / scaleFactor);
		}
		return result;
	}

	private static void CalculateBounds(GfxCellCollection cells, ref Point ptLeftTop, ref Point ptRightBottom)
	{
		Debug.Assert(cells != null);
		foreach (GfxCell cell in cells)
		{
			if (cell.Visible && !(cell.Size == Size.Empty))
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

	private Rectangle GetOverallBounds(GfxCellCollection cells)
	{
		bool flag = true;
		Rectangle rectangle = Rectangle.Empty;
		foreach (GfxCell cell in cells)
		{
			Rectangle rectangle2 = new Rectangle(new Point(cell.Location.X, cell.Location.Y), new Size(cell.Width, cell.Height));
			if (flag)
			{
				flag = false;
				rectangle = rectangle2;
			}
			else
			{
				rectangle = Rectangle.Union(rectangle, rectangle2);
			}
		}
		return rectangle;
	}

	private bool Intersects(Rectangle testRect)
	{
		if (_bounds.IntersectsWith(testRect))
		{
			return true;
		}
		return false;
	}
}
