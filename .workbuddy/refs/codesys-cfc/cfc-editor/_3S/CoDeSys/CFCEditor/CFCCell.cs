using System;
using System.Collections.Generic;
using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class CFCCell : GfxCell, ICFCCell, IGfxCell
{
	private GfxEdAdapter _adapter;

	private long _nItemId;

	private static readonly Brush HOVER_BRUSH = new SolidBrush(Color.FromArgb(96, Color.Gray));

	public GfxEdAdapter Adapter => _adapter;

	public long ItemId => _nItemId;

	public IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			ICFCItem val = Adapter.Host.ImplementationObject.Find(ItemId);
			if (val == null)
			{
				return null;
			}
			return val.InputAssistantCategories;
		}
	}

	protected Color DarkBackColor => ControlPaint.Dark(base.BackColor);

	protected Color SelectedBackColor => Color.FromArgb(base.BackColor.B, base.BackColor.R, base.BackColor.G);

	protected Color SelectedDarkBackColor => ControlPaint.Dark(SelectedBackColor);

	IEnumerable<IGfxCell> IGfxCell.Cells
	{
		get
		{
			if (Cells == null)
			{
				yield break;
			}
			foreach (GfxCell cell in Cells)
			{
				if (cell is IGfxCell)
				{
					yield return (IGfxCell)cell;
				}
			}
		}
	}

	IGfxCell IGfxCell.Parent
	{
		get
		{
			GfxCell parent = base.Parent;
			return (IGfxCell)(object)((parent is IGfxCell) ? parent : null);
		}
	}

	public CFCCell(GfxEdAdapter adapter, long nItemId)
	{
		_adapter = adapter;
		_nItemId = nItemId;
	}

	public abstract GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative);

	IGfxCell ICFCCell.GetNeighborCell(NeighborDirection direction, bool alternative)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Expected I4, but got Unknown
		GfxCell neighborCell = GetNeighborCell((GfxDirection)direction, alternative);
		return (IGfxCell)(object)((neighborCell is IGfxCell) ? neighborCell : null);
	}

	protected abstract CFCTextCell GetInputAssistantTargetCell();

	public void InputAssistantCompleted(string stText)
	{
		GetInputAssistantTargetCell()?.DoEdit(stText);
	}

	protected override void OnMouseEnter(EventArgs e)
	{
		base.OnMouseEnter(e);
		Refresh();
	}

	protected override void OnMouseLeave(EventArgs e)
	{
		base.OnMouseLeave(e);
		Refresh();
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (UserCanSelect && this == Adapter.Control.HoveredCell)
		{
			e.Graphics.FillRectangle(HOVER_BRUSH, base.AbsoluteBounds);
		}
	}

	IGfxCell IGfxCell.GetChildAt(Point point)
	{
		GfxCell childAt = GetChildAt(point);
		return (IGfxCell)(object)((childAt is IGfxCell) ? childAt : null);
	}

	bool IGfxCell.Contains(IGfxCell cell, bool recursive)
	{
		if (cell is GfxCell)
		{
			return Contains((GfxCell)(object)cell, recursive);
		}
		return false;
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
