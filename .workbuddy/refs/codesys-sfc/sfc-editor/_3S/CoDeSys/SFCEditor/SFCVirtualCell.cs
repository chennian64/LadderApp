using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCVirtualCell : SFCCell
{
	private int _xLine;

	private int _yLine;

	private int _iLineHeight;

	private Rectangle _rSelection;

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle displayRectangleChildren = base.DisplayRectangleChildren;
			return Rectangle.Union(new Rectangle(0, 0, base.Width + DebugRect.Width, base.Height), displayRectangleChildren);
		}
	}

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public SFCVirtualCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public void ConnectionLine(int xLine, int yLine, int iLineHeight)
	{
		_xLine = xLine;
		_yLine = yLine;
		_iLineHeight = iLineHeight;
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
			if (bAlternative)
			{
				ISFCElement val = (ISFCElement)(object)FindParent(base.Item);
				if (val != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val).Id);
				}
			}
			else
			{
				ISFCElement val2 = FindPredecessor(base.Item);
				if (val2 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val2).Id);
				}
			}
			break;
		case GfxDirection.Down:
		{
			ISFCItem item = base.Item;
			if (bAlternative)
			{
				ISFCElement val3 = (ISFCElement)(object)FindParent(base.Item);
				if (val3 != null)
				{
					item = (ISFCItem)(object)val3;
				}
			}
			ISFCElement val4 = FindSuccessor(item);
			if (val4 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val4).Id);
			}
			break;
		}
		case GfxDirection.Right:
			if (!bAlternative)
			{
				ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
				return base.Adapter.GetCell(((ISFCItem)element.Name).Id);
			}
			break;
		}
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle rSelection = _rSelection;
		rSelection.Inflate(-2, -2);
		ControlPaint.DrawBorder(e.Graphics, rSelection, Color.LightGray, ButtonBorderStyle.Dotted);
		using (Pen pen = new Pen(Color.LightGray))
		{
			e.Graphics.DrawLine(pen, new Point(base.AbsoluteBounds.Left + _xLine, base.AbsoluteBounds.Top + _yLine), new Point(base.AbsoluteBounds.Left + _xLine, base.AbsoluteBounds.Top + _yLine + _iLineHeight));
		}
		Color color = Color.Transparent;
		if (_bAdded)
		{
			color = Color.Green;
		}
		else if (_bDeleted)
		{
			color = Color.Blue;
		}
		else if (_bChanged)
		{
			color = Color.Red;
		}
		else if (_bAccepted)
		{
			color = Color.Gold;
		}
		if (color != Color.Transparent)
		{
			using (Pen pen2 = new Pen(color, 3f))
			{
				Rectangle rSelection2 = _rSelection;
				rSelection2.Inflate(1, 1);
				rSelection2.Width--;
				rSelection2.Height--;
				e.Graphics.DrawRectangle(pen2, rSelection2);
			}
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle rSelection = _rSelection;
			rSelection.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, rSelection);
		}
	}

	public void SetSelectionRectangle(Rectangle rect)
	{
		_rSelection = rect;
	}
}
