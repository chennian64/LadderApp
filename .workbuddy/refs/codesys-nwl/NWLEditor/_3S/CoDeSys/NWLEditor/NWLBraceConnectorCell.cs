#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLBraceConnectorCell : AbstractNWLConnectorCell
{
	private bool _bDoubled;

	public bool AllowParallelConversion { get; set; }

	public override bool UserCanSelect
	{
		get
		{
			if (DisplayRectangle.IsEmpty)
			{
				return false;
			}
			return true;
		}
	}

	public bool Doubled
	{
		get
		{
			return _bDoubled;
		}
		set
		{
			_bDoubled = value;
		}
	}

	public override bool CanDelete
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public NWLBraceConnectorCell(long lItemId, bool bInput)
		: base(lItemId, bInput, 0)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		Color backColor = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color = base.ForeColor;
		bool flag = false;
		if (_online != null && _online.Valid && _online.Type == NWLOnlineValueType.typeBool)
		{
			uint? value = _online.Value;
			if (value.HasValue)
			{
				flag = true;
				color = ((_online.FlowState == FlowControlState.FlowNotReached) ? Color.Gray : ((value != 0) ? Color.Blue : Color.Black));
			}
			else
			{
				flag = false;
				color = Color.Gray;
			}
		}
		if (_online != null && _online.WiredOr != null && _online.WiredOr.Valid && _online.WiredOr.Type == NWLOnlineValueType.typeBool)
		{
			uint? value2 = _online.WiredOr.Value;
			if (value2.HasValue && value2 != 0)
			{
				flag = true;
				color = Color.Blue;
			}
		}
		if (base.Focused)
		{
			Brush brush = PaintObjects.GetBrush(Color.FromArgb(247, 226, 234));
			Rectangle absoluteBounds = base.AbsoluteBounds;
			if (_bDoubled)
			{
				absoluteBounds.Inflate(1, 0);
				absoluteBounds.Width++;
			}
			else
			{
				absoluteBounds.Inflate(2, 0);
			}
			absoluteBounds.Height++;
			e.Graphics.FillRectangle(brush, absoluteBounds);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, color, backColor);
		}
		else if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(2, 0);
			e.Graphics.FillRectangle(Brushes.LightGray, absoluteBounds2);
		}
		Pen pen = PaintObjects.GetPen(color);
		int num = ((!flag) ? 1 : 3);
		if (_bDoubled)
		{
			if (flag)
			{
				Brush brush2 = PaintObjects.GetBrush(color);
				e.Graphics.FillRectangle(brush2, base.AbsoluteBounds);
			}
			else
			{
				e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
			}
		}
		else
		{
			int num2 = base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2;
			for (int i = 0; i < num; i++)
			{
				e.Graphics.DrawLine(pen, num2 - num / 2 + i, base.AbsoluteBounds.Top, num2 - num / 2 + i, base.AbsoluteBounds.Bottom);
			}
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	public override Pos GetDropPosition(object o, Point p)
	{
		if (AcceptDropAt(o, Pos.Left) && Contains(Pos.Left, p, out var r))
		{
			return Pos.Left;
		}
		if (AcceptDropAt(o, Pos.Right) && Contains(Pos.Right, p, out r))
		{
			return Pos.Right;
		}
		return Pos.None;
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		//IL_017a: Unknown result type (might be due to invalid IL or missing references)
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			long positionType = NWLElementPosition.GetPositionType((long)base.Tag);
			IType type;
			if (o is IToolBoxItem)
			{
				IToolBoxItem val = (IToolBoxItem)((o is IToolBoxItem) ? o : null);
				if (val == NWLToolBoxItem.Contact || val == NWLToolBoxItem.ContactNegated)
				{
					if (pos == Pos.Left && positionType == 140737488355328L)
					{
						return true;
					}
					if (pos == Pos.Right && positionType == 158329674399744L)
					{
						return true;
					}
				}
				else if (val == NWLToolBoxItem.Branch)
				{
					return base.AcceptsBranch;
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTree val2 = (IBoxTree)((o is IBoxTree) ? o : null);
				if (val2 is IBoxTreeOperand)
				{
					IBoxTreeOperand val3 = (IBoxTreeOperand)(object)((val2 is IBoxTreeOperand) ? val2 : null);
					if (val3 != null && string.Compare(val3.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
					{
						if (pos == Pos.Left && positionType == 140737488355328L)
						{
							return true;
						}
						if (pos == Pos.Right && positionType == 158329674399744L)
						{
							return true;
						}
					}
				}
			}
			else if (o is IOperand)
			{
				IOperand val4 = (IOperand)((o is IOperand) ? o : null);
				if (!val4.Flags.Jump && !val4.Flags.Return)
				{
					if (pos == Pos.Left && positionType == 140737488355328L)
					{
						return true;
					}
					if (pos == Pos.Right && positionType == 158329674399744L)
					{
						return true;
					}
				}
			}
			else if (o is string && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null && (int)type.Class == 0)
			{
				if (pos == Pos.Left && positionType == 140737488355328L)
				{
					return true;
				}
				if (pos == Pos.Right && positionType == 158329674399744L)
				{
					return true;
				}
			}
		}
		return false;
	}

	public override void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		if (AcceptDropAt(dropObj, Pos.Left) || AcceptDropAt(dropObj, Pos.Right))
		{
			int num = 3;
			Rectangle r;
			bool num2 = Contains(Pos.Inside, dropPoint, out r);
			if (num2)
			{
				num++;
			}
			Point[] array = new Point[4];
			array[0].X = r.Left;
			if (num2)
			{
				array[0].X--;
			}
			array[0].Y = base.AbsoluteBounds.Top;
			array[1].X = r.Left + num;
			array[1].Y = array[0].Y;
			array[2].X = array[1].X;
			array[2].Y = base.AbsoluteBounds.Bottom;
			array[3].X = array[0].X;
			array[3].Y = array[2].Y;
			Brush brush = Brushes.LightGray;
			if (num2)
			{
				brush = Brushes.LightGreen;
				num--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
	}

	public override bool Contains(Pos position, Point p, out Rectangle r)
	{
		if (position == Pos.Inside || position == Pos.Left || position == Pos.Right)
		{
			int width = 3;
			r = new Rectangle(base.AbsoluteBounds.Left, base.AbsoluteBounds.Top, width, base.AbsoluteBounds.Height);
			return r.Contains(p);
		}
		r = default(Rectangle);
		return false;
	}
}
