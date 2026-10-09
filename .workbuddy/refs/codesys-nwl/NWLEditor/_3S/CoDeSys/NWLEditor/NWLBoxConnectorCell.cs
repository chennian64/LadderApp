using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLBoxConnectorCell : AbstractNWLConnectorCell, INWLDragCell
{
	public bool Reference { get; set; }

	public bool AllowInputBefore { get; set; }

	public bool AllowSetOutput { get; set; }

	public override bool CanDelete
	{
		get
		{
			return _bCanDelete;
		}
		set
		{
			_bCanDelete = value;
		}
	}

	public NWLBoxConnectorCell(long lItemId, bool bInput, int nIndex)
		: base(lItemId, bInput, nIndex)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color baseColor = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color = (base.Selected ? ControlPaint.Dark(baseColor) : base.ForeColor);
		if (Reference)
		{
			Pen anyPen = PaintObjects.GetAnyPen(color, 1);
			int num = base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2;
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left, num - 4, base.AbsoluteBounds.Right, num - 4);
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left, num - 4, base.AbsoluteBounds.Left + 2, num - 6);
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left, num - 4, base.AbsoluteBounds.Left + 2, num - 2);
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Right, num - 4, base.AbsoluteBounds.Right - 2, num - 6);
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Right, num - 4, base.AbsoluteBounds.Right - 2, num - 2);
		}
	}

	public override Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out var r))
		{
			return Pos.Up;
		}
		if (AcceptDropAt(objectToDrop, Pos.Inside) && Contains(Pos.Inside, p, out r))
		{
			return Pos.Inside;
		}
		return Pos.None;
	}

	public bool CanBeginDrag(Point p)
	{
		return base.AbsoluteBounds.Contains(p);
	}

	public override void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		int num = base.AbsoluteBounds.Height / 4 + 2;
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			num = base.AbsoluteBounds.Height / 6 + 1;
			bool num2 = Contains(Pos.Up, dropPoint, out r);
			if (num2)
			{
				num++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left + 2;
			if (num2)
			{
				array[0].X--;
			}
			array[0].Y = r.Bottom - 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y - 2 * num;
			array[2].X = array[1].X + num;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num2)
			{
				brush = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			num = base.AbsoluteBounds.Height / 4 + 1;
			bool num3 = Contains(Pos.Inside, dropPoint, out r);
			if (num3)
			{
				num++;
			}
			Point[] array = new Point[4];
			array[0].X = r.Left;
			if (num3)
			{
				array[0].X--;
			}
			array[0].Y = r.Top + r.Height / 2;
			array[1].X = array[0].X + num;
			array[1].Y = array[0].Y - num;
			array[2].X = array[1].X + num;
			array[2].Y = array[0].Y;
			array[3].X = array[1].X;
			array[3].Y = array[0].Y + num;
			Color color = Color.LightGray;
			if (num3)
			{
				color = Color.LightGreen;
			}
			Brush brush2 = PaintObjects.GetBrush(color);
			e.Graphics.FillPolygon(brush2, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		//IL_0243: Unknown result type (might be due to invalid IL or missing references)
		//IL_024a: Invalid comparison between Unknown and I4
		//IL_025d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0275: Unknown result type (might be due to invalid IL or missing references)
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			IType type;
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if (pos == Pos.Inside && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch) && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && !base.Input && base.AcceptsBranch)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsBox && nWLToolBoxItem.IsBox)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsAssignment && nWLToolBoxItem == NWLToolBoxItem.Assignment)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsCoil && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.CoilSet))
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsContact && base.Boolean.HasValue && base.Boolean.Value && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated))
				{
					return true;
				}
				if (pos == Pos.Up && nWLToolBoxItem == NWLToolBoxItem.Input && AllowInputBefore)
				{
					return true;
				}
				if (pos == Pos.Inside && o == NWLToolBoxItem.LDBranchPoint && nWLEditor != null)
				{
					if (nWLEditor.BranchStartPoint == null)
					{
						return base.AcceptsBranchStart;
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
			}
			else if (o is IBoxTree)
			{
				IBoxTree val = (IBoxTree)((o is IBoxTree) ? o : null);
				if (nWLEditor != null && nWLEditor.DraggedCell is NWLBoxConnectorCell)
				{
					NWLBoxConnectorCell nWLBoxConnectorCell = (base.Control.Parent as NWLEditor).DraggedCell as NWLBoxConnectorCell;
					if (nWLBoxConnectorCell.GetItemId == base.GetItemId && nWLBoxConnectorCell.Input == base.Input && nWLBoxConnectorCell.Index != base.Index && pos == Pos.Inside)
					{
						if (base.Input)
						{
							return true;
						}
						return AllowSetOutput;
					}
				}
				else if (val is IBoxTreeOperand)
				{
					if (pos == Pos.Inside && base.AcceptsContact)
					{
						return true;
					}
				}
				else if (val is IBoxTreeBox && pos == Pos.Inside && base.AcceptsBox)
				{
					return true;
				}
			}
			else if (o is string && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null)
			{
				if ((int)type.Class == 28)
				{
					if (pos == Pos.Inside && base.AcceptsBox)
					{
						return true;
					}
				}
				else if ((int)type.Class == 0 && base.Input && pos == Pos.Inside && nWLEditor != null && (int)nWLEditor.View == 0)
				{
					return true;
				}
			}
		}
		return false;
	}
}
