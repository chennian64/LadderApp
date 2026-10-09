#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLContactCell : AbstractNWLBasicCell, IHasOnlineValue, INWLDragCell, INWLDropCell, IHasRelatedMonitoringCell
{
	private bool _bCoil;

	private bool _bAllowSplit;

	private bool _bNoDropBoxes;

	private char _cModifier;

	private Pos _HiddenInsertion;

	private INWLOnlineValue _online;

	private NWLMonitoringTextCell _monitoringTextCell;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public bool Coil
	{
		get
		{
			return _bCoil;
		}
		set
		{
			_bCoil = value;
		}
	}

	public bool NoDropBoxes
	{
		get
		{
			return _bNoDropBoxes;
		}
		set
		{
			_bNoDropBoxes = value;
		}
	}

	public char Modifier
	{
		get
		{
			return _cModifier;
		}
		set
		{
			_cModifier = value;
		}
	}

	public Pos HiddenInsertion
	{
		get
		{
			return _HiddenInsertion;
		}
		set
		{
			_HiddenInsertion = value;
		}
	}

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}

	public bool AllowSplit
	{
		get
		{
			return _bAllowSplit;
		}
		set
		{
			_bAllowSplit = value;
		}
	}

	public NWLMonitoringTextCell MonitoringCell
	{
		get
		{
			return _monitoringTextCell;
		}
		set
		{
			_monitoringTextCell = value;
		}
	}

	public NWLContactCell(long nItemId)
		: base(nItemId)
	{
		_monitoringTextCell = null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		_ = Color.Transparent;
		Color color2 = ((!(color == Color.Transparent)) ? ControlPaint.Dark(color) : base.ForeColor);
		Brush brush = PaintObjects.GetBrush(color);
		Pen pen = PaintObjects.GetPen(color2);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.X = (absoluteBounds.Left + absoluteBounds.Right - absoluteBounds.Height) / 2;
		absoluteBounds.Width = absoluteBounds.Height;
		absoluteBounds.Inflate(-1, -1);
		Rectangle rect = absoluteBounds;
		rect.Inflate(3, 3);
		rect.Width++;
		rect.Height++;
		if (base.Selected)
		{
			e.Graphics.FillRectangle(brush, rect);
		}
		if (_online != null)
		{
			Color color3 = Color.Transparent;
			Color color4 = Color.Transparent;
			if (_online.FlowState == FlowControlState.FlowNotReached)
			{
				color3 = ControlPaint.Light(Color.LightGray);
				color4 = ControlPaint.Dark(color3);
			}
			else if (_online.FlowState == FlowControlState.FlowReached)
			{
				color3 = (Color)Attrs.FlowControlBox[StandardCellAttributes.BACK_COLOR];
				color4 = (Color)Attrs.FlowControlBox[StandardCellAttributes.FORE_COLOR];
			}
			Rectangle rect2 = absoluteBounds;
			rect2.Inflate(4, 4);
			e.Graphics.FillRectangle(PaintObjects.GetBrush(color3), rect2);
			e.Graphics.DrawRectangle(PaintObjects.GetPen(color4), rect2);
		}
		int num = ((_online != null) ? 2 : 3);
		if (_bCoil)
		{
			Point[] array = new Point[8];
			array[0].X = absoluteBounds.Left + 2;
			array[0].Y = absoluteBounds.Top;
			array[1].X = absoluteBounds.Left;
			array[1].Y = (absoluteBounds.Top + absoluteBounds.Bottom - absoluteBounds.Height / 2) / 2;
			array[2].X = absoluteBounds.Left;
			array[2].Y = (absoluteBounds.Top + absoluteBounds.Bottom + absoluteBounds.Height / 2) / 2;
			array[3].X = absoluteBounds.Left + 2;
			array[3].Y = absoluteBounds.Bottom;
			array[4].X = absoluteBounds.Left + num + 2;
			array[4].Y = absoluteBounds.Bottom;
			array[5].X = absoluteBounds.Left + num;
			array[5].Y = (absoluteBounds.Top + absoluteBounds.Bottom + absoluteBounds.Height / 2) / 2;
			array[6].X = absoluteBounds.Left + num;
			array[6].Y = (absoluteBounds.Top + absoluteBounds.Bottom - absoluteBounds.Height / 2) / 2;
			array[7].X = absoluteBounds.Left + num + 2;
			array[7].Y = absoluteBounds.Top;
			for (int i = 0; i < 8; i++)
			{
				array[i].X--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(pen, array);
			array[0].X = absoluteBounds.Right - 2;
			array[0].Y = absoluteBounds.Top;
			array[1].X = absoluteBounds.Right;
			array[1].Y = (absoluteBounds.Top + absoluteBounds.Bottom - absoluteBounds.Height / 2) / 2;
			array[2].X = absoluteBounds.Right;
			array[2].Y = (absoluteBounds.Top + absoluteBounds.Bottom + absoluteBounds.Height / 2) / 2;
			array[3].X = absoluteBounds.Right - 2;
			array[3].Y = absoluteBounds.Bottom;
			array[4].X = absoluteBounds.Right - num - 2;
			array[4].Y = absoluteBounds.Bottom;
			array[5].X = absoluteBounds.Right - num;
			array[5].Y = (absoluteBounds.Top + absoluteBounds.Bottom + absoluteBounds.Height / 2) / 2;
			array[6].X = absoluteBounds.Right - num;
			array[6].Y = (absoluteBounds.Top + absoluteBounds.Bottom - absoluteBounds.Height / 2) / 2;
			array[7].X = absoluteBounds.Right - num - 2;
			array[7].Y = absoluteBounds.Top;
			for (int j = 0; j < 8; j++)
			{
				array[j].X++;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(pen, array);
		}
		else
		{
			e.Graphics.FillRectangle(brush, absoluteBounds.Left - 1, absoluteBounds.Top, num, absoluteBounds.Height);
			e.Graphics.DrawRectangle(pen, absoluteBounds.Left - 1, absoluteBounds.Top, num, absoluteBounds.Height);
			e.Graphics.FillRectangle(brush, absoluteBounds.Right - num + 1, absoluteBounds.Top, num, absoluteBounds.Height);
			e.Graphics.DrawRectangle(pen, absoluteBounds.Right - num + 1, absoluteBounds.Top, num, absoluteBounds.Height);
		}
		if (base.Focused)
		{
			Rectangle rectangle = absoluteBounds;
			rectangle.Inflate(3, 3);
			rectangle.Width++;
			rectangle.Height++;
			ControlPaint.DrawFocusRectangle(e.Graphics, rectangle, color2, color);
		}
		int num2 = (base.AbsoluteBounds.Top + base.AbsoluteBounds.Bottom) / 2;
		Color color5 = Color.Black;
		Color color6 = Color.Black;
		Color color7 = Color.Black;
		int num3 = 1;
		int num4 = 1;
		if (base.BackColor == Color.Transparent)
		{
			color5 = base.ForeColor;
			color6 = base.ForeColor;
			color7 = base.ForeColor;
		}
		NWLCalculatedOnlineValue nWLCalculatedOnlineValue = _online as NWLCalculatedOnlineValue;
		if (!_bCoil && nWLCalculatedOnlineValue != null)
		{
			if (nWLCalculatedOnlineValue.Valid)
			{
				num4 = 3;
				if (nWLCalculatedOnlineValue.WiredOr != null && nWLCalculatedOnlineValue.WiredOr.Valid)
				{
					uint? value = nWLCalculatedOnlineValue.WiredOr.Value;
					color6 = ((!value.HasValue) ? Color.Gray : ((nWLCalculatedOnlineValue.WiredOr.FlowState == FlowControlState.FlowNotReached) ? Color.Gray : ((value == 0) ? Color.Black : Color.Blue)));
				}
				else
				{
					uint? value2 = nWLCalculatedOnlineValue.Value;
					color6 = ((!value2.HasValue) ? Color.Gray : ((_online.FlowState == FlowControlState.FlowNotReached) ? Color.Gray : ((value2 == 0) ? Color.Black : Color.Blue)));
				}
			}
			INWLOnlineValue input = nWLCalculatedOnlineValue.GetInput(0);
			if (input != null && input.Valid)
			{
				uint? value3 = input.Value;
				if (value3.HasValue)
				{
					num3 = 3;
					color5 = ((input.FlowState == FlowControlState.FlowNotReached) ? Color.Gray : ((value3 == 0) ? Color.Black : Color.Blue));
				}
				else
				{
					color5 = Color.Gray;
				}
			}
		}
		else if (_bCoil && _online != null && _online.Valid)
		{
			uint? value4 = _online.Value;
			if (value4.HasValue)
			{
				num3 = 3;
				if (_online.FlowState == FlowControlState.FlowNotReached)
				{
					color5 = Color.Gray;
				}
				else if (_online.FlowState == FlowControlState.FlowReached || _online.FlowState == FlowControlState.Monitored)
				{
					color5 = ((value4 == 0) ? Color.Black : Color.Blue);
				}
			}
			else
			{
				color5 = Color.Gray;
			}
		}
		Pen anyPen = PaintObjects.GetAnyPen(color5, num3);
		Pen anyPen2 = PaintObjects.GetAnyPen(color6, num4);
		e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left + ((num3 != 3 || !_bCoil) ? 1 : (-1)), num2, absoluteBounds.Left - 1, num2);
		if (!_bCoil)
		{
			e.Graphics.DrawLine(anyPen2, absoluteBounds.Right + 1, num2, base.AbsoluteBounds.Right + num4, num2);
		}
		if (_cModifier != 0)
		{
			Size size = e.Graphics.MeasureString("R", base.Font).ToSize();
			absoluteBounds.Width -= size.Width;
			absoluteBounds.Height -= size.Height;
			Point point = new Point((absoluteBounds.Left + absoluteBounds.Right + 1) / 2, (absoluteBounds.Top + absoluteBounds.Bottom + 1) / 2);
			using Brush brush2 = new SolidBrush(color7);
			e.Graphics.DrawString(_cModifier.ToString(), base.Font, brush2, point);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b5: Unknown result type (might be due to invalid IL or missing references)
		if (o != null)
		{
			NWLEditor nWLEditor = null;
			if (base.Control.Parent is NWLEditor)
			{
				nWLEditor = base.Control.Parent as NWLEditor;
			}
			if (base.Tag is long && o is INWLItem)
			{
				NWLElementPosition.Split((long)base.Tag, out var idElement, out var _);
				if (idElement == ((INWLItem)o).Id)
				{
					return false;
				}
			}
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if ((pos & (Pos.Left | Pos.Right)) > Pos.None && !Coil && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated || nWLToolBoxItem.IsBox))
				{
					return true;
				}
				if ((pos & (Pos.Up | Pos.Down)) > Pos.None && !Coil && (nWLToolBoxItem == NWLToolBoxItem.ContactParallel || nWLToolBoxItem == NWLToolBoxItem.ContactParallelNegated))
				{
					return true;
				}
				if (pos == Pos.Up && Coil && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilSet || nWLToolBoxItem == NWLToolBoxItem.CoilReset))
				{
					return true;
				}
				if (pos == Pos.Right && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch) && AllowSplit && !(base.TopLevelParent as NWLNetworkCell).ReadOnly)
				{
					return true;
				}
				if (!Coil && pos == Pos.Inside && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated))
				{
					return true;
				}
				if (Coil && pos == Pos.Inside && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.CoilSet))
				{
					return true;
				}
			}
			else
			{
				if (nWLEditor != null && o is IBoxTree && nWLEditor.DraggedCell is NWLBoxConnectorCell)
				{
					return false;
				}
				IType type;
				if (o is IBoxTree)
				{
					IBoxTree val = (IBoxTree)((o is IBoxTree) ? o : null);
					if (val is IBoxTreeOperand)
					{
						IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((val is IBoxTreeOperand) ? val : null);
						if (!Coil && val2 != null && string.Compare(val2.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
						{
							return true;
						}
						switch (pos)
						{
						case Pos.Up:
							return true;
						case Pos.Down:
							if (!Coil)
							{
								return true;
							}
							break;
						}
					}
					IBoxTreeBox4 val3 = (IBoxTreeBox4)(object)((val is IBoxTreeBox4) ? val : null);
					if (val3 != null)
					{
						if ((pos & (Pos.Left | Pos.Right)) > Pos.None && val3.Ordinary && !Coil)
						{
							return true;
						}
						if ((pos & (Pos.Left | Pos.Right)) > Pos.None && !val3.Ordinary && !Coil)
						{
							return true;
						}
					}
				}
				else if (o is IOperand)
				{
					IOperand val4 = (IOperand)((o is IOperand) ? o : null);
					if ((pos == Pos.Up) & Coil)
					{
						return true;
					}
					if ((pos == Pos.Inside) & Coil)
					{
						return true;
					}
					if (!Coil && !val4.Flags.Jump && !val4.Flags.Return)
					{
						return true;
					}
				}
				else if (o is string && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null && (int)type.Class == 0)
				{
					if (Coil)
					{
						return pos == Pos.Up;
					}
					return true;
				}
			}
		}
		return false;
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(objectToDrop, Pos.Left) && Contains(Pos.Left, p, out var r))
		{
			return Pos.Left;
		}
		if (AcceptDropAt(objectToDrop, Pos.Right) && Contains(Pos.Right, p, out r))
		{
			return Pos.Right;
		}
		if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out r))
		{
			return Pos.Up;
		}
		if (AcceptDropAt(objectToDrop, Pos.Down) && Contains(Pos.Down, p, out r))
		{
			return Pos.Down;
		}
		if (AcceptDropAt(objectToDrop, Pos.Inside) && Contains(Pos.Inside, p, out r))
		{
			return Pos.Inside;
		}
		return Pos.None;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		int num = base.AbsoluteBounds.Height / 2;
		int num2 = num / 4 + 2;
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.Left) && (_HiddenInsertion & Pos.Left) == 0)
		{
			bool num3 = Contains(Pos.Left, dropPoint, out r);
			if (num3)
			{
				num2++;
			}
			Point[] array = new Point[4];
			array[0].X = r.Left;
			if (num3)
			{
				array[0].X--;
			}
			array[0].Y = (base.AbsoluteBounds.Top + base.AbsoluteBounds.Bottom) / 2;
			array[1].X = array[0].X + num2;
			array[1].Y = array[0].Y - num2;
			array[2].X = array[1].X + num2;
			array[2].Y = array[0].Y;
			array[3].X = array[1].X;
			array[3].Y = array[0].Y + num2;
			Brush brush = Brushes.LightGray;
			if (num3)
			{
				brush = Brushes.LightGreen;
				num2--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Right) && (_HiddenInsertion & Pos.Right) == 0)
		{
			bool num4 = Contains(Pos.Right, dropPoint, out r);
			if (num4)
			{
				num2++;
			}
			Point[] array = new Point[4];
			array[0].X = r.Left;
			if (num4)
			{
				array[0].X--;
			}
			array[0].Y = (base.AbsoluteBounds.Top + base.AbsoluteBounds.Bottom) / 2;
			array[1].X = array[0].X + num2;
			array[1].Y = array[0].Y - num2;
			array[2].X = array[1].X + num2;
			array[2].Y = array[0].Y;
			array[3].X = array[1].X;
			array[3].Y = array[0].Y + num2;
			Brush brush = Brushes.LightGray;
			if (num4)
			{
				brush = Brushes.LightGreen;
				num2--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		num2 = num / 4 + 1;
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			bool num5 = Contains(Pos.Up, dropPoint, out r);
			if (num5)
			{
				num2++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num5)
			{
				array[0].X--;
			}
			array[0].Y = r.Bottom;
			array[1].X = array[0].X + num2;
			array[1].Y = array[0].Y - 2 * num2;
			array[2].X = array[1].X + num2;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num5)
			{
				brush = Brushes.LightGreen;
				num2--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Down))
		{
			bool num6 = Contains(Pos.Down, dropPoint, out r);
			if (num6)
			{
				num2++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num6)
			{
				array[0].X--;
			}
			array[0].Y = r.Top;
			array[1].X = array[0].X + num2;
			array[1].Y = array[0].Y + 2 * num2;
			array[2].X = array[1].X + num2;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num6)
			{
				brush = Brushes.LightGreen;
				num2--;
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			string replaceShortCut = Strings.ReplaceShortCut;
			SizeF sizeF = e.Graphics.MeasureString(replaceShortCut, base.Font);
			Rectangle rect = new Rectangle((base.AbsoluteBounds.Left + base.AbsoluteBounds.Right - (int)sizeF.Width) / 2, (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top - (int)sizeF.Height) / 2, (int)sizeF.Width, (int)sizeF.Height);
			int num7 = 1;
			bool num8 = Contains(Pos.Inside, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			rect.Inflate(1, 1);
			if (num8)
			{
				rect.Inflate(1, 1);
				num7++;
				brush = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush, rect);
			e.Graphics.DrawString(replaceShortCut, base.Font, Brushes.Black, rect.Left + num7, rect.Top + num7);
			e.Graphics.DrawRectangle(Pens.Black, rect);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		int num = base.AbsoluteBounds.Height / 2;
		int num2 = num / 4 + 2;
		switch (position)
		{
		case Pos.Left:
			r = new Rectangle(base.AbsoluteBounds.Left + 2 * num, (base.AbsoluteBounds.Top + base.AbsoluteBounds.Bottom) / 2 - num2, 2 * num2, 2 * num2);
			break;
		case Pos.Right:
			r = new Rectangle(base.AbsoluteBounds.Right - 2 * num - num2, (base.AbsoluteBounds.Top + base.AbsoluteBounds.Bottom) / 2 - num2, 2 * num2, 2 * num2);
			break;
		case Pos.Up:
			num2 = num / 4 + 1;
			r = new Rectangle((base.AbsoluteBounds.Right + base.AbsoluteBounds.Left) / 2 + 2 * num, base.AbsoluteBounds.Top, 2 * num2, 2 * num2);
			break;
		case Pos.Down:
			num2 = num / 4 + 1;
			r = new Rectangle((base.AbsoluteBounds.Right + base.AbsoluteBounds.Left) / 2 + 2 * num, base.AbsoluteBounds.Bottom - 2 * num2, 2 * num2, 2 * num2);
			break;
		case Pos.Inside:
			r = base.AbsoluteBounds;
			r.X = (r.Left + r.Right - r.Height) / 2;
			r.Width = r.Height;
			r.Inflate(-1, -1);
			break;
		default:
			r = default(Rectangle);
			return false;
		}
		return r.Contains(p);
	}

	public bool CanBeginDrag(Point p)
	{
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.X = (absoluteBounds.Left + absoluteBounds.Right - absoluteBounds.Height) / 2;
		absoluteBounds.Width = absoluteBounds.Height;
		absoluteBounds.Inflate(4, 4);
		return absoluteBounds.Contains(p);
	}
}
