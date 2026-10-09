#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLNavigationConnectorCell : AbstractNWLConnectorCell
{
	private AbstractNWLCell _mainCell;

	private Pos _position;

	public Pos Position
	{
		get
		{
			return _position;
		}
		set
		{
			_position = value;
		}
	}

	public AbstractNWLCell MainCell => _mainCell;

	public NWLNavigationConnectorCell(AbstractNWLCell mainCell)
	{
		_mainCell = mainCell;
		base.Tag = mainCell.Tag;
		base.Attributes = Attrs.Connector;
		_position = Pos.Left;
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null && o is IToolBoxItem && pos == Pos.Inside && o == NWLToolBoxItem.LDBranchPoint && base.Control.Parent is NWLEditor)
		{
			if ((base.Control.Parent as NWLEditor).BranchStartPoint == null)
			{
				return true;
			}
			if (!base.PossibleEndPoint)
			{
				return false;
			}
			if (base.AcceptsBranchEnd)
			{
				return true;
			}
		}
		return false;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color baseColor = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color = (base.Selected ? ControlPaint.Dark(baseColor) : base.ForeColor);
		if (!(base.BackColor == Color.Transparent))
		{
			_ = base.ForeColor;
		}
		else
		{
			_ = Color.White;
		}
		int num = base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2;
		_ = base.AbsoluteBounds.Height / 2;
		int iWidth = 1;
		Pen anyPen = PaintObjects.GetAnyPen(color, iWidth);
		PaintObjects.GetAnyPen(color, 1);
		e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left, num, base.AbsoluteBounds.Right, num);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = (base.Selected ? ControlPaint.Dark(color) : base.ForeColor);
		if (!(base.BackColor == Color.Transparent))
		{
			_ = base.ForeColor;
		}
		else
		{
			_ = Color.White;
		}
		PaintObjects.GetAnyPen(color2, 1);
		_ = base.AbsoluteBounds.Top;
		_ = base.AbsoluteBounds.Height / 2;
		_ = base.AbsoluteBounds.Height / 2;
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, color2, color);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}
}
