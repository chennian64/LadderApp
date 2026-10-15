#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCBoxElementCell : CFCBasicElementCell, ICFCBoxElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	private Image _image;

	private Rectangle _rImageLocation;

	private Rectangle _rPlusBounds = Rectangle.Empty;

	public Image Image
	{
		get
		{
			return _image;
		}
		set
		{
			_image = value;
		}
	}

	public Rectangle ImageLocation
	{
		get
		{
			return _rImageLocation;
		}
		set
		{
			_rImageLocation = value;
		}
	}

	internal Rectangle ParametersButtonBounds
	{
		get
		{
			Rectangle result = Rectangle.Empty;
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCElement4 val = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
			if (val != null && ((ICFCElement)val).Parameters != null && ((ICFCElement)val).Parameters.Count > 0)
			{
				Rectangle absoluteBounds = base.AbsoluteBounds;
				Size size = base.Control.CreateGraphics().MeasureString(Strings.ParamatersButtonText, base.Font).ToSize();
				result = new Rectangle(absoluteBounds.Left + 2, absoluteBounds.Bottom - base.Adapter.GridSize - 1, size.Width + 2, size.Height + 2);
			}
			return result;
		}
	}

	public CFCBoxElementCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId, bHasExecutionOrder: true)
	{
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		return GetInputAssistantTargetCell(bComplex: true);
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Y += base.Adapter.GridSize;
		absoluteBounds.Height -= base.Adapter.GridSize;
		DrawBorder(e.Graphics, absoluteBounds);
		DrawBookmarkIfSet(e.Graphics, bOffset: true);
		DrawBreakpointIfSet(e.Graphics, bOffset: true);
		DrawCurrentStatementIfSet(e.Graphics, bOffset: true);
		DrawParameterButton(e.Graphics);
		DrawMessageIndications(e.Graphics);
		DrawExtensibleInputParanthesis(e.Graphics);
	}

	private void DrawExtensibleInputParanthesis(Graphics graphics)
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement5 val = (ICFCElement5)(object)((obj is ICFCElement5) ? obj : null);
		if (val == null || !val.ContainsExtensibleInputs)
		{
			return;
		}
		IEnumerable<long> source = from q in ((IEnumerable)((ICFCElement)val).Inputs).OfType<ICFCExtensiblePin>()
			where q.IsExtensiblePin
			select q into p
			select ((ICFCItem)p).Id;
		int num = -1;
		int num2 = -1;
		int num3 = -1;
		foreach (GfxCell cell in base.Cells)
		{
			if (cell is CFCCell && source.Any((long p) => p == (cell as CFCCell).ItemId))
			{
				int num4 = (cell.AbsoluteBounds.Top + cell.AbsoluteBounds.Bottom) / 2;
				if (num == -1)
				{
					num = num4;
				}
				if (num2 < num4)
				{
					num2 = num4;
				}
			}
			else if (cell is CFCTextCell && cell.AbsoluteBounds.Bottom > num)
			{
				num3 = Math.Max(num3, cell.AbsoluteBounds.Width);
			}
		}
		int num5 = base.AbsoluteBounds.Left + num3 - 10;
		int num6 = num5;
		if (source.Count() > 1)
		{
			num6 = num5 + base.Adapter.GridSize / 2;
			Point point = new Point(num5, num);
			Point point2 = new Point(num6, num);
			Point point3 = new Point(num6, num2);
			Point point4 = new Point(num5, num2);
			graphics.DrawLines(Pens.Black, new Point[4] { point, point2, point3, point4 });
		}
		int num7 = base.Adapter.GridSize / 3;
		Point point5 = new Point(num6 + num7 + 5, (num + num2) / 2);
		Point pt = new Point(point5.X - num7, point5.Y);
		Point pt2 = new Point(point5.X + num7, point5.Y);
		Point pt3 = new Point(point5.X, point5.Y - num7);
		Point pt4 = new Point(point5.X, point5.Y + num7);
		_rPlusBounds = new Rectangle(pt.X, pt3.Y, num7 * 2, num7 * 2);
		graphics.DrawLine(Pens.Black, pt, pt2);
		graphics.DrawLine(Pens.Black, pt3, pt4);
	}

	private void DrawParameterButton(Graphics g)
	{
		if (ParametersButtonBounds != Rectangle.Empty)
		{
			Color color = (base.Selected ? Color.FromArgb(240, 200, 215) : Color.FromArgb(202, 217, 240));
			g.FillRectangle(new SolidBrush(color), ParametersButtonBounds);
			g.DrawRectangle(new Pen(ControlPaint.Dark(color)), ParametersButtonBounds);
			g.DrawString(Strings.ParamatersButtonText, base.Font, Brushes.Black, ParametersButtonBounds.Location.X + 1, ParametersButtonBounds.Y + 2);
		}
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		Point pointControl = base.Control.PointToClient(System.Windows.Forms.Control.MousePosition);
		Point pt = base.Control.PointToCanvas(pointControl);
		if (ParametersButtonBounds.Contains(pt))
		{
			EditParametersCommand editParametersCommand = new EditParametersCommand();
			string[] arguments = editParametersCommand.CreateBatchArguments();
			editParametersCommand.ExecuteBatch(arguments);
		}
		else if (_rPlusBounds.Contains(pt))
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			if (val != null)
			{
				ICFCItem obj2 = val.Texts[val.Inputs.Count - 1];
				ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
				AddPinToComplexElementAction action = new AddPinToComplexElementAction(base.Adapter.Host, base.ItemId, val.Inputs.Count, (PinDirection)0, bExtensiblePin: true, val2.Text);
				base.Adapter.Host.PerformAction((IUndoableAction)(object)action, recordForUndo: true, restoreOldSelection: false);
			}
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		absoluteBounds.Y += base.Adapter.GridSize;
		absoluteBounds.Height -= base.Adapter.GridSize;
		if (_image != null)
		{
			e.Graphics.DrawImage(_image, base.AbsoluteLocation.X + _rImageLocation.X, base.AbsoluteLocation.Y + _rImageLocation.Y, _rImageLocation.Width, _rImageLocation.Height);
		}
		DrawExecutionOrder(e.Graphics, bOffset: true);
		DrawPreparedParameters(e.Graphics);
	}

	private void DrawPreparedParameters(Graphics graphics)
	{
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(graphics != null);
		ICFCItem val = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		Debug.Assert(val != null);
		try
		{
			bool flag = false;
			if ((!(base.Control.Parent is CFCEditor) || string.IsNullOrEmpty(((CFCEditor)base.Control.Parent).OnlineState.InstancePath)) ? (val is ICFCElement4 && ((ICFCElement4)val).PreparedParameters != null && ((ICFCElement4)val).PreparedParameters.Count > 0) : CFCPreparedParameterHandler.Instance.GetParameters(base.ItemId).Any())
			{
				Pen red = Pens.Red;
				Rectangle rectangle = new Rectangle(ParametersButtonBounds.Right, ParametersButtonBounds.Top - 1, base.Adapter.GridSize, base.Adapter.GridSize);
				Point point = new Point(rectangle.Left + rectangle.Width / 2 - 2, rectangle.Top + rectangle.Height / 2);
				Point pt = new Point(rectangle.Left + (point.X - rectangle.Left) / 2, point.Y);
				Point pt2 = new Point(point.X + (rectangle.Right - point.X) / 2, point.Y);
				graphics.DrawLine(red, pt, pt2);
				Point pt3 = new Point(pt.X + (point.X - pt.X) / 2, point.Y - (point.Y - rectangle.Top) / 2);
				Point pt4 = new Point(point.X + (pt2.X - point.X) / 2, point.Y + (rectangle.Bottom - point.Y) / 2);
				graphics.DrawLine(red, pt3, pt4);
				Point pt5 = new Point(pt3.X + rectangle.Width / 4, pt3.Y);
				Point pt6 = new Point(pt4.X - rectangle.Width / 4, pt4.Y);
				graphics.DrawLine(red, pt5, pt6);
			}
		}
		catch
		{
		}
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		switch (direction)
		{
		case GfxDirection.Left:
			if (val.Inputs.Count > 0)
			{
				ICFCItem obj5 = val.Texts[0];
				ICFCText val5 = (ICFCText)(object)((obj5 is ICFCText) ? obj5 : null);
				if (val5.Modifiable)
				{
					return base.Adapter.GetCellForItem(((ICFCItem)val5).Id);
				}
				ICFCItem obj6 = val.Inputs[0];
				ICFCPin val6 = (ICFCPin)(object)((obj6 is ICFCPin) ? obj6 : null);
				return base.Adapter.GetCellForItem(((ICFCItem)val6).Id);
			}
			break;
		case GfxDirection.Right:
			if (val.Outputs.Count > 0)
			{
				ICFCItem obj3 = val.Texts[val.Inputs.Count];
				ICFCText val3 = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
				if (val3.Modifiable)
				{
					return base.Adapter.GetCellForItem(((ICFCItem)val3).Id);
				}
				ICFCItem obj4 = val.Outputs[0];
				ICFCPin val4 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
				return base.Adapter.GetCellForItem(((ICFCItem)val4).Id);
			}
			break;
		case GfxDirection.Up:
		{
			ICFCItem obj2 = val.Texts[val.Inputs.Count + val.Outputs.Count];
			ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			return base.Adapter.GetCellForItem(((ICFCItem)val2).Id);
		}
		}
		return null;
	}

	public override GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction)
	{
		int num = -1;
		int num2 = -1;
		bool flag = false;
		bool flag2 = false;
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		ICFCItem obj2 = base.Adapter.Host.ImplementationObject.Find(textCell.ItemId);
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		int num3 = val.Texts.IndexOf(((ICFCItem)val2).Id);
		if (num3 >= 0 && num3 < val.Inputs.Count)
		{
			num = num3;
		}
		else if (num3 >= val.Inputs.Count && num3 < val.Inputs.Count + val.Outputs.Count)
		{
			num2 = num3 - val.Inputs.Count;
		}
		else if (num3 == val.Inputs.Count + val.Outputs.Count)
		{
			flag = true;
		}
		else
		{
			if (num3 != val.Inputs.Count + val.Outputs.Count + 1)
			{
				return null;
			}
			flag2 = true;
		}
		switch (direction)
		{
		case GfxDirection.Left:
			if (num >= 0)
			{
				return base.Adapter.GetCellForItem(val.Inputs[num].Id);
			}
			if (num2 >= 0)
			{
				return this;
			}
			break;
		case GfxDirection.Right:
			if (num >= 0)
			{
				return this;
			}
			if (num2 >= 0)
			{
				return base.Adapter.GetCellForItem(val.Outputs[num2].Id);
			}
			break;
		case GfxDirection.Up:
			if (num > 0)
			{
				return base.Adapter.GetCellForItem(val.Texts[num - 1].Id);
			}
			if (num2 > 0)
			{
				return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + num2 - 1].Id);
			}
			if (num == 0 || num2 == 0)
			{
				return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + val.Outputs.Count].Id);
			}
			if (flag)
			{
				return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + val.Outputs.Count + 1].Id);
			}
			break;
		case GfxDirection.Down:
			if (num >= 0 && num < val.Inputs.Count - 1)
			{
				return base.Adapter.GetCellForItem(val.Texts[num + 1].Id);
			}
			if (num2 >= 0 && num2 < val.Outputs.Count - 1)
			{
				return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + num2 + 1].Id);
			}
			if (flag2)
			{
				return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + val.Outputs.Count].Id);
			}
			if (flag)
			{
				return this;
			}
			break;
		}
		return null;
	}

	public override CFCTextCell GetTextCellForPinCell(CFCPinCell pinCell)
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Invalid comparison between Unknown and I4
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(pinCell.ItemId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		ICFCItem obj2 = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val2 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
		bool flag = (int)val.Direction == 1;
		int num = ((ICFCItem)val).OwningList.IndexOf(((ICFCItem)val).Id);
		if (num < 0)
		{
			return null;
		}
		if (flag)
		{
			return base.Adapter.GetCellForItem(val2.Texts[val2.Inputs.Count + num].Id) as CFCTextCell;
		}
		return base.Adapter.GetCellForItem(val2.Texts[num].Id) as CFCTextCell;
	}

	internal override CFCTextCell GetNameTextCell()
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val != null)
		{
			return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count + val.Outputs.Count].Id) as CFCTextCell;
		}
		return null;
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
