#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Runtime.CompilerServices;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class CFCBasicElementCell : CFCCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	private bool _bHasExecutionOrder;

	protected bool _bAdded;

	protected bool _bDeleted;

	protected bool _bChanged;

	protected bool _bAccepted;

	protected bool _bDeletedAfter;

	protected bool _bDeletedBefore;

	private static readonly StringFormat s_stringFormat;

	private static readonly Pen EXECUTIONORDER_FOREGROUND_PEN;

	private static readonly Brush EXECUTIONORDER_FOREGROUND_BRUSH;

	private static readonly Brush EXECUTIONORDER_BACKGROUND_BRUSH;

	public bool GroupEnabled { get; set; }

	public override Rectangle DisplayRectangle
	{
		get
		{
			Rectangle result = new Rectangle(Point.Empty, base.Size);
			if (_bHasExecutionOrder)
			{
				result.X -= base.Adapter.GridSize;
				result.Width += base.Adapter.GridSize;
				result.Height += base.Adapter.GridSize;
			}
			return result;
		}
	}

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	ICFCTextCell ICFCBasicElementCell.NameTextCell => (ICFCTextCell)(object)GetNameTextCell();

	public bool Added
	{
		get
		{
			return _bAdded;
		}
		set
		{
			_bAdded = value;
		}
	}

	public bool Deleted
	{
		get
		{
			return _bDeleted;
		}
		set
		{
			_bDeleted = value;
		}
	}

	public bool Changed
	{
		get
		{
			return _bChanged;
		}
		set
		{
			_bChanged = value;
		}
	}

	public bool Accepted
	{
		get
		{
			return _bAccepted;
		}
		set
		{
			_bAccepted = value;
		}
	}

	public bool DeletedAfter
	{
		get
		{
			return _bDeletedAfter;
		}
		set
		{
			_bDeletedAfter = value;
		}
	}

	public bool DeletedBefore
	{
		get
		{
			return _bDeletedBefore;
		}
		set
		{
			_bDeletedBefore = value;
		}
	}

	int ICFCBasicElementCell.MaxInputPinCount
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCElement) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCElement)obj2).MaxInputPinCount;
		}
	}

	int ICFCBasicElementCell.MaxOutputPinCount
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCElement) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCElement)obj2).MaxOutputPinCount;
		}
	}

	int ICFCBasicElementCell.MinInputPinCount
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCElement) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCElement)obj2).MinInputPinCount;
		}
	}

	int ICFCBasicElementCell.MinOutputPinCount
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCElement) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCElement)obj2).MinOutputPinCount;
		}
	}

	static CFCBasicElementCell()
	{
		EXECUTIONORDER_FOREGROUND_PEN = new Pen(Color.DarkGreen);
		EXECUTIONORDER_FOREGROUND_BRUSH = new SolidBrush(Color.DarkGreen);
		EXECUTIONORDER_BACKGROUND_BRUSH = new SolidBrush(Color.FromArgb(234, 247, 226));
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Center;
		s_stringFormat.LineAlignment = StringAlignment.Center;
	}

	public CFCBasicElementCell(GfxEdAdapter adapter, long nItemId, bool bHasExecutionOrder)
		: base(adapter, nItemId)
	{
		_bHasExecutionOrder = bHasExecutionOrder;
	}

	public abstract CFCTextCell GetTextCellForPinCell(CFCPinCell pinCell);

	ICFCTextCell ICFCBasicElementCell.GetTextCellForPinCell(ICFCPinCell pinCell)
	{
		return (ICFCTextCell)(object)GetTextCellForPinCell(pinCell as CFCPinCell);
	}

	public abstract GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction);

	IGfxCell ICFCBasicElementCell.GetNeighborCellOfTextCell(ICFCTextCell textCell, NeighborDirection direction)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Expected I4, but got Unknown
		GfxCell neighborCellOfTextCell = GetNeighborCellOfTextCell(textCell as CFCTextCell, (GfxDirection)direction);
		return (IGfxCell)(object)((neighborCellOfTextCell is IGfxCell) ? neighborCellOfTextCell : null);
	}

	internal abstract CFCTextCell GetNameTextCell();

	protected void DrawBorder(Graphics g, Rectangle rect)
	{
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e5: Expected I4, but got Unknown
		Debug.Assert(g != null);
		bool flag = false;
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
		if (val != null)
		{
			ICFCPage owningPage = val.OwningPage;
			if (owningPage != null)
			{
				int num = ((ICFCItem)owningPage).Bounds.Width;
				if (num <= 0)
				{
					num = OptionsHelper.DefaultPageWidth;
				}
				int num2 = ((ICFCItem)owningPage).Bounds.Height;
				if (num2 <= 0)
				{
					num2 = OptionsHelper.DefaultPageHeight;
				}
				int num3 = owningPage.MarginWidth;
				if (num3 <= 0)
				{
					num3 = OptionsHelper.DefaultMarginWidth;
				}
				num *= base.Adapter.GridSize;
				num2 *= base.Adapter.GridSize;
				num3 *= base.Adapter.GridSize;
				PageArea pageArea = val.PageArea;
				if (!((int)pageArea switch
				{
					1 => new Rectangle(0, 0, num3, num2), 
					2 => new Rectangle(num - num3, 0, num3, num2), 
					3 => new Rectangle(0, 0, num3 + (num - 2 * num3), num2), 
					4 => new Rectangle(num3, 0, num - num3, num2), 
					_ => new Rectangle(num3, 0, num - 2 * num3, num2), 
				}).Contains(base.AbsoluteBounds))
				{
					flag = true;
				}
			}
		}
		Color color = (base.Selected ? base.SelectedBackColor : base.BackColor);
		Color color2 = (base.Selected ? base.SelectedDarkBackColor : base.DarkBackColor);
		if (!base.Selected)
		{
			if (_bAdded)
			{
				color2 = Color.Green;
			}
			else if (_bDeleted)
			{
				color2 = Color.Blue;
			}
			else if (_bChanged)
			{
				color2 = Color.Red;
			}
			else if (_bAccepted)
			{
				color2 = Color.Gold;
			}
		}
		if (flag && !base.Adapter.PrintMode)
		{
			using Brush brush = new HatchBrush(HatchStyle.BackwardDiagonal, Color.Red, color);
			using Pen pen = new Pen(Color.Red);
			g.FillRectangle(brush, rect);
			g.DrawRectangle(pen, rect);
		}
		else
		{
			float width = ((base.Selected || _bAccepted || _bAdded || _bChanged || _bDeleted) ? 3f : 1f);
			using Brush brush2 = new SolidBrush(color);
			using Pen pen2 = new Pen(color2, width);
			g.FillRectangle(brush2, rect);
			g.DrawRectangle(pen2, rect);
		}
		if (!GroupEnabled || base.Selected)
		{
			return;
		}
		color = base.SelectedBackColor;
		color2 = base.SelectedDarkBackColor;
		float width2 = 3f;
		using (new SolidBrush(color))
		{
			using Pen pen3 = new Pen(color2, width2);
			g.DrawRectangle(pen3, rect);
		}
	}

	protected void DrawExecutionOrder(Graphics g, bool bOffset)
	{
		Debug.Assert(g != null);
		ICFCItem val = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		int executionOrder = base.Adapter.Host.ImplementationObject.GetExecutionOrder(val);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Rectangle rectangle = new Rectangle(absoluteBounds.Right - base.Adapter.GridSize, absoluteBounds.Top - base.Adapter.GridSize / 2 - 1, (executionOrder > 99) ? (2 * base.Adapter.GridSize) : base.Adapter.GridSize, base.Adapter.GridSize);
		if (bOffset)
		{
			rectangle.Offset(0, base.Adapter.GridSize);
		}
		GraphicsHelper.FillRoundRectangle(g, EXECUTIONORDER_BACKGROUND_BRUSH, rectangle, 3);
		GraphicsHelper.DrawRoundRectangle(g, EXECUTIONORDER_FOREGROUND_PEN, rectangle, 3);
		using Font font = new Font(base.Font.FontFamily, 4f * base.Font.Size / 5f);
		g.DrawString(executionOrder.ToString(), font, EXECUTIONORDER_FOREGROUND_BRUSH, rectangle, s_stringFormat);
	}

	protected void DrawBookmarkIfSet(Graphics g, bool bOffset)
	{
		IBookmarkManager bookmarkMgrOrNull = APEnvironment.BookmarkMgrOrNull;
		if (bookmarkMgrOrNull != null && bookmarkMgrOrNull.GetBookmark(base.Adapter.Host.ProjectHandle, base.Adapter.Host.ObjectGuid, PositionHelper.CombinePosition(base.ItemId, 0)) != null)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			Rectangle rect = new Rectangle(absoluteBounds.Left, absoluteBounds.Top + 1, base.Adapter.GridSize, base.Adapter.GridSize - 2);
			if (bOffset)
			{
				rect.Offset(0, base.Adapter.GridSize);
			}
			g.FillRectangle(Brushes.Cyan, rect);
			g.DrawRectangle(Pens.DarkCyan, rect);
		}
	}

	protected void DrawBreakpointIfSet(Graphics g, bool bOffset)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0147: Unknown result type (might be due to invalid IL or missing references)
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		if (base.Adapter.Host.OnlineState.OnlineApplication == Guid.Empty)
		{
			return;
		}
		IBPManager7 bPMgrOrNull = APEnvironment.BPMgrOrNull;
		if (bPMgrOrNull == null)
		{
			return;
		}
		IBP[] breakpoints = bPMgrOrNull.GetBreakpoints(base.Adapter.Host.OnlineState.OnlineApplication, base.Adapter.Host.ProjectHandle, base.Adapter.Host.ObjectGuid);
		IBP val = null;
		if (breakpoints != null)
		{
			IBP[] array = breakpoints;
			foreach (IBP val2 in array)
			{
				PositionHelper.SplitPosition(val2.Position, out var nPositionId, out var _);
				if (nPositionId == base.ItemId)
				{
					val = val2;
					break;
				}
			}
		}
		if (val == null)
		{
			return;
		}
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Point point = new Point(absoluteBounds.Left + base.Adapter.GridSize / 2, absoluteBounds.Top + base.Adapter.GridSize / 2);
		int num = base.Adapter.GridSize / 2 - 2;
		Rectangle rectangle = new Rectangle(point.X - num, point.Y - num, 2 * num, 2 * num);
		if (bOffset)
		{
			rectangle.Offset(0, base.Adapter.GridSize);
		}
		if (bPMgrOrNull != null)
		{
			IBPHelper val3 = ((IBPManager3)bPMgrOrNull).CreateBreakpointHelper();
			if (val3 is IBPHelper2)
			{
				((IBPHelper2)val3).PaintBreakpoint(val, base.Adapter.Host.OnlineState.InstancePath, g, rectangle);
			}
			else
			{
				val3.PaintBreakpoint(val, g, rectangle);
			}
		}
		else if (val.IsEnabled)
		{
			g.FillEllipse(Brushes.DarkRed, rectangle);
			g.DrawEllipse(Pens.DarkRed, rectangle);
		}
		else
		{
			g.FillEllipse(Brushes.LightGray, rectangle);
			g.DrawEllipse(Pens.DarkRed, rectangle);
		}
	}

	protected void DrawCurrentStatementIfSet(Graphics g, bool bOffset)
	{
		if (base.Adapter.CurrentPositionId == base.ItemId && base.Adapter.InlineMonitoring != null)
		{
			_ = base.AbsoluteBounds;
			int num = base.AbsoluteBounds.X + base.Adapter.GridSize / 2 - 4;
			int num2 = base.AbsoluteBounds.Y + base.Adapter.GridSize / 2 - 4;
			if (bOffset)
			{
				num2 += base.Adapter.GridSize;
			}
			Point[] points = new Point[8]
			{
				new Point(num, num2 + 2),
				new Point(num + 4, num2 + 2),
				new Point(num + 4, num2),
				new Point(num + 8, num2 + 4),
				new Point(num + 4, num2 + 8),
				new Point(num + 4, num2 + 6),
				new Point(num, num2 + 6),
				new Point(num, num2 + 2)
			};
			g.FillPolygon(Brushes.Yellow, points);
			g.DrawPolygon(Pens.Black, points);
		}
	}

	protected override void OnSelectedChanged(EventArgs e)
	{
		base.OnSelectedChanged(e);
		Invalidate();
	}

	protected CFCTextCell GetInputAssistantTargetCell(bool bComplex)
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val == null)
		{
			return null;
		}
		int num = (bComplex ? (val.Inputs.Count + val.Outputs.Count) : 0);
		ICFCItem obj2 = val.Texts[num];
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		return base.Adapter.GetCellForItem(((ICFCItem)val2).Id) as CFCTextCell;
	}

	protected CFCTextCell GetTextCellOfSimpleElement()
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCItem obj2 = ((ICFCElement)((obj is ICFCElement) ? obj : null)).Texts[0];
		ICFCText val = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		return base.Adapter.GetCellForItem(((ICFCItem)val).Id) as CFCTextCell;
	}

	protected void DrawMessageIndications(Graphics g)
	{
		if (base.Adapter.Control.Parent is CFCEditor)
		{
			IEnumerable<MessageIndication> messageIndications = (base.Adapter.Control.Parent as CFCEditor).MessageIndicationController.GetMessageIndications((MessageIndication p) => p.ItemId == base.ItemId);
			if (messageIndications.Any())
			{
				GetNameTextCell()?.DrawMessageIndication(g, messageIndications);
			}
		}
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
