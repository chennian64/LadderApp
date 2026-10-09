using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public abstract class SFCCell : GfxCell, IModificationCell
{
	protected static readonly int SHADOW_WIDTH = 0;

	protected static readonly Brush HOVER_BRUSH = new SolidBrush(Color.FromArgb(96, Color.Gray));

	private SFCGfxAdapter _adapter;

	protected bool _bAdded;

	protected bool _bDeleted;

	protected bool _bChanged;

	protected bool _bAccepted;

	protected bool _bEmbedded;

	protected int _nPinExtension;

	public SFCGfxAdapter Adapter => _adapter;

	protected virtual string DebugString => $"[{ItemId:d} ({Item.IdParent:d})]";

	protected virtual Rectangle DebugRect
	{
		get
		{
			if (Adapter.DebugMode)
			{
				GfxEdControl control = base.Control;
				if (control != null)
				{
					using (Graphics graphics = control.CreateGraphics())
					{
						string debugString = DebugString;
						Size size = graphics.MeasureString(debugString, base.Font, -1).ToSize();
						return new Rectangle(base.AbsoluteBounds.Right, base.AbsoluteBounds.Top, size.Width + 4, size.Height);
					}
				}
			}
			return new Rectangle(base.AbsoluteBounds.Right, base.AbsoluteBounds.Top, 0, 0);
		}
	}

	protected Color ActiveSelectionColor => ControlPaint.Light(ControlPaint.Dark(SelectionFaceColor));

	public virtual bool OnlineActive => false;

	protected Color OnlineActiveColor => SFCGfxAdapter.OnlineActiveColor;

	public IInputAssistantCategory[] InputAssistantCategories => Common.GetInputAssistentCategories(Adapter.Implementation, Adapter.Implementation.FindItem(ItemId));

	public long ItemId
	{
		get
		{
			long result = Adapter.Implementation.IDVOID;
			try
			{
				result = (long)base.Tag;
			}
			catch
			{
			}
			return result;
		}
	}

	public ISFCItem Item => Adapter.Implementation.FindItem(ItemId);

	public virtual Color SelectionFaceColor => SFCGfxAdapter.SelectionFaceColor;

	public virtual Color SelectionLineColor => SFCGfxAdapter.SelectionLineColor;

	protected Color DarkBackColor => ControlPaint.Dark(base.BackColor);

	protected Color SelectedBackColor => Color.FromArgb(base.BackColor.B, base.BackColor.R, base.BackColor.G);

	protected Color SelectedDarkBackColor => ControlPaint.Dark(SelectedBackColor);

	protected Rectangle DisplayRectangleChildren
	{
		get
		{
			Rectangle rectangle = new Rectangle(0, 0, 0, 0);
			bool flag = true;
			foreach (SFCCell cell in base.Cells)
			{
				if (cell.Visible)
				{
					Rectangle displayRectangle = cell.DisplayRectangle;
					Rectangle rectangle2 = new Rectangle(cell.Location.X + displayRectangle.X, cell.Location.Y + displayRectangle.Y, displayRectangle.Width, displayRectangle.Height);
					if (flag)
					{
						rectangle = rectangle2;
						flag = false;
					}
					else
					{
						rectangle = Rectangle.Union(rectangle, rectangle2);
					}
				}
			}
			return rectangle;
		}
	}

	public virtual Rectangle LayoutRectangle => DisplayRectangle;

	protected virtual bool CanHoover => true;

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

	public bool Embedded
	{
		get
		{
			return _bEmbedded;
		}
		set
		{
			_bEmbedded = value;
		}
	}

	public virtual Rectangle BoundingBoxWithSubelements => base.AbsoluteBounds;

	public virtual Rectangle BoundingBoxElement => base.AbsoluteBounds;

	public virtual int LineX => 0;

	public virtual int LineY => 0;

	public virtual int LineHeight => _nPinExtension;

	public int PinExtension
	{
		get
		{
			return _nPinExtension;
		}
		set
		{
			_nPinExtension = value;
		}
	}

	public SFCCell(SFCGfxAdapter adapter)
	{
		_adapter = adapter;
	}

	protected ISFCContainer FindParent(ISFCItem item)
	{
		ISFCElement element = Adapter.Implementation.GetElement(item);
		ISFCElement element2 = Adapter.Implementation.GetElement(((ISFCItem)element).IdParent);
		ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
		if (val != null)
		{
			while (!(val is ISFCSegmentElement))
			{
				ISFCElement element3 = Adapter.Implementation.GetElement(((ISFCItem)val).IdParent);
				if (element3 == null || element3 is ISFCMacro)
				{
					return null;
				}
				val = (ISFCContainer)(object)((element3 is ISFCContainer) ? element3 : null);
			}
			return val;
		}
		return null;
	}

	protected ISFCElement FindPredecessor(ISFCItem item)
	{
		bool bSibling = false;
		return FindPredecessor(item, out bSibling);
	}

	protected ISFCElement FindPredecessor(ISFCItem item, out bool bSibling)
	{
		bSibling = false;
		if (item != null)
		{
			ISFCElement element = Adapter.Implementation.GetElement(item);
			ISFCElement element2 = Adapter.Implementation.GetElement(((ISFCItem)element).IdParent);
			ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
			if (val != null)
			{
				int num = val.Find(element);
				if (num >= 1 && num < val.Count)
				{
					bSibling = true;
					return val.Get(num - 1);
				}
				while (!(val is ISFCSegmentElement))
				{
					ISFCElement element3 = Adapter.Implementation.GetElement(((ISFCItem)val).IdParent);
					if (element3 == null || element3 is ISFCMacro)
					{
						return null;
					}
					val = (ISFCContainer)(object)((element3 is ISFCContainer) ? element3 : null);
				}
				return (ISFCElement)(object)val;
			}
		}
		return null;
	}

	protected ISFCElement FindSuccessor(ISFCItem item)
	{
		bool bSibling = false;
		return FindSuccessor(item, out bSibling);
	}

	protected ISFCElement FindSuccessor(ISFCItem item, out bool bSibling)
	{
		bSibling = false;
		ISFCElement element = Adapter.Implementation.GetElement(item);
		ISFCElement element2 = Adapter.Implementation.GetElement(((ISFCItem)element).IdParent);
		ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
		if (val != null)
		{
			int num = val.Find(element);
			if (num >= 0 && num < val.Count - 1)
			{
				bSibling = true;
				return val.Get(num + 1);
			}
			while (!(val is ISFCSegmentElement))
			{
				ISFCElement element3 = Adapter.Implementation.GetElement(((ISFCItem)val).IdParent);
				if (element3 == null || element3 is ISFCMacro)
				{
					return null;
				}
				if (element3 is ISFCBranch)
				{
					return element3;
				}
				val = (ISFCContainer)(object)((element3 is ISFCContainer) ? element3 : null);
			}
			return FindSuccessor((ISFCItem)(object)val);
		}
		return null;
	}

	protected void PaintDebugInfo(PaintEventArgs e)
	{
		if (Adapter.DebugMode)
		{
			string debugString = DebugString;
			using Brush brush = new SolidBrush(Color.Magenta);
			e.Graphics.DrawString(debugString, base.Font, brush, DebugRect);
		}
	}

	public abstract SFCTextCell GetInputAssistantTargetCell();

	public abstract GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative);

	public void InputAssistantCompleted(string stText)
	{
		GetInputAssistantTargetCell()?.DoEdit(stText);
	}

	protected override void OnMouseEnter(EventArgs e)
	{
		base.OnMouseEnter(e);
		if (CanHoover)
		{
			Refresh();
		}
	}

	protected override void OnMouseLeave(EventArgs e)
	{
		base.OnMouseLeave(e);
		if (CanHoover)
		{
			Refresh();
		}
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (UserCanSelect && CanHoover && this == Adapter.Control.HoveredCell && Adapter.HangingDropStartCell == null)
		{
			e.Graphics.FillRectangle(HOVER_BRUSH, base.AbsoluteBounds);
		}
	}

	protected bool OnlineVarRefActive(IOnlineVarRef onlinevarref)
	{
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		if (onlinevarref != null)
		{
			VarRefState state = onlinevarref.State;
			if ((int)state == 0)
			{
				TypeClass @class = ((IType)onlinevarref.Expression.Type).Class;
				if ((int)@class == 0)
				{
					return (bool)onlinevarref.Value;
				}
			}
		}
		return false;
	}

	protected virtual Rectangle ExtentToPredecesssor(Rectangle r)
	{
		bool bSibling;
		ISFCElement val = FindPredecessor(Item, out bSibling);
		if (val != null)
		{
			SFCCell sFCCell = Adapter.GetCell(((ISFCItem)val).Id) as SFCCell;
			int num = 0;
			if (sFCCell is SFCStepCell)
			{
				num = (sFCCell as SFCStepCell).LowerPinHeight;
			}
			else if (sFCCell is SFCTransitionCell)
			{
				num = (sFCCell as SFCTransitionCell).YOffset - 4;
			}
			else if (sFCCell is SFCMacroCell)
			{
				num = (sFCCell as SFCMacroCell).LowerPinHeight;
			}
			else if (sFCCell is SFCJumpCell)
			{
				num = (sFCCell as SFCJumpCell).LineHeight - (sFCCell as SFCJumpCell).YOffset - 2;
			}
			else if (sFCCell is SFCBranchCell)
			{
				num = (sFCCell as SFCBranchCell).PinLen - (bSibling ? 1 : 0);
			}
			r.Offset(0, -num);
			r.Height += num;
		}
		return r;
	}
}
