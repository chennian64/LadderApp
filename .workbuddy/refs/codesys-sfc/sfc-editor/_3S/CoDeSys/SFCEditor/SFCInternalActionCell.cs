using System.Drawing;
using System.Drawing.Text;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCInternalActionCell : SFCMonitoringCell
{
	protected static readonly int TRANS_Y_OFFSET = 2;

	private bool _bEntry;

	private StringFormat _format;

	public bool Entry => _bEntry;

	public override Rectangle DisplayRectangle
	{
		get
		{
			int num = base.Width;
			if (base.HasChildren && !(base.Cells[0] is SFCPropertyTextCell))
			{
				GfxCell gfxCell = base.Cells[0];
				num = gfxCell.Location.X + gfxCell.Size.Width;
			}
			return new Rectangle(0, 0, num + DebugRect.Width, base.Height);
		}
	}

	public override Size PreferredSize => base.Size;

	protected override Rectangle DebugRect
	{
		get
		{
			_ = base.DebugRect;
			int num = 0;
			return new Rectangle(base.AbsoluteBounds.Right + num, base.AbsoluteBounds.Top, 0, 0);
		}
	}

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public SFCInternalActionCell(SFCGfxAdapter adapter, bool bEntry)
		: base(adapter)
	{
		_bEntry = bEntry;
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = StringAlignment.Center;
			_format.HotkeyPrefix = HotkeyPrefix.None;
			_format.LineAlignment = StringAlignment.Center;
			_format.Trimming = StringTrimming.None;
			_format.FormatFlags |= StringFormatFlags.NoWrap;
		}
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
		{
			ISFCElement element3 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val4 = (ISFCStep)(object)((element3 is ISFCStep) ? element3 : null);
			if (bAlternative)
			{
				ISFCElement val5 = FindPredecessor((ISFCItem)(object)val4);
				if (val5 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val5).Id);
				}
				return base.Adapter.GetCell(((ISFCItem)((ISFCElement)val4).Name).Id);
			}
			return base.Adapter.GetCell(((ISFCItem)val4).Id);
		}
		case GfxDirection.Left:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val2 = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			if (!bAlternative && !_bEntry && Common.GetIdentifier(val2.EntryAction.Value.Value).Length > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val2.EntryAction).Id);
			}
			break;
		}
		case GfxDirection.Right:
		{
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val3 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
			if (bAlternative)
			{
				if (val3.ActionCount > 0)
				{
					return base.Adapter.GetCell(((ISFCItem)val3.GetActionAssociation(0)).Id);
				}
				break;
			}
			if (_bEntry && Common.GetIdentifier(val3.ExitAction.Value.Value).Length > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val3.ExitAction).Id);
			}
			if (val3.ActionCount > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val3.GetActionAssociation(0)).Id);
			}
			break;
		}
		case GfxDirection.Down:
		{
			ISFCElement val = FindSuccessor(base.Item);
			if (val != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val).Id);
			}
			break;
		}
		}
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		Color color = ((!base.Selected) ? (OnlineActive ? base.OnlineActiveColor : SFCGfxAdapter.FaceColor) : (OnlineActive ? base.ActiveSelectionColor : SelectionFaceColor));
		using Pen pen = new Pen(ControlPaint.Dark(color));
		if (base.Selected)
		{
			using Brush brush = new SolidBrush(color);
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		e.Graphics.DrawRectangle(pen, absoluteBounds);
		absoluteBounds.Inflate(-1, -1);
		using Brush brush2 = new SolidBrush(base.Selected ? base.SelectedDarkBackColor : (OnlineActive ? SFCGfxAdapter.FaceColor : base.ForeColor));
		e.Graphics.DrawString(_bEntry ? "E" : "X", base.Font, brush2, absoluteBounds, _format);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-1, -1);
			absoluteBounds.Width++;
			absoluteBounds.Height++;
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds);
		}
	}
}
