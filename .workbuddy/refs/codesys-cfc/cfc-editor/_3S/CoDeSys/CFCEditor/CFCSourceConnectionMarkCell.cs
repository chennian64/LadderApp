using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSourceConnectionMarkCell : CFCBasicElementCell, ICFCSourceConnectionMarkCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	public CFCSourceConnectionMarkCell(GfxEdAdapter adapter, long itemId)
		: base(adapter, itemId, bHasExecutionOrder: false)
	{
	}

	internal override CFCTextCell GetNameTextCell()
	{
		return GetTextCellOfSimpleElement();
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		CFCTextCell textCellOfSimpleElement = GetTextCellOfSimpleElement();
		if (textCellOfSimpleElement == null)
		{
			return null;
		}
		switch (direction)
		{
		case GfxDirection.Left:
			return GetNeighborCellOfTextCell(textCellOfSimpleElement, direction);
		case GfxDirection.Right:
		{
			using (IEnumerator<ICFCItem> enumerator = Common.GetSinkConnectionMarks(base.Adapter.Host.ImplementationObject, textCellOfSimpleElement.Text).GetEnumerator())
			{
				if (enumerator.MoveNext())
				{
					ICFCItem current = enumerator.Current;
					if (current is ICFCElement2)
					{
						base.Adapter.Host.SelectedPageIds = new long[1] { ((ICFCElement2)((current is ICFCElement2) ? current : null)).OwningPageId };
					}
					return base.Adapter.GetCellForItem(current.Id);
				}
			}
			return null;
		}
		default:
			return null;
		}
	}

	public override GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction)
	{
		if (direction == GfxDirection.Left)
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			return base.Adapter.GetCellForItem(val.Inputs[0].Id);
		}
		return this;
	}

	public override CFCTextCell GetTextCellForPinCell(CFCPinCell pinCell)
	{
		return GetTextCellOfSimpleElement();
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		using (Brush brush = new SolidBrush(base.Selected ? base.SelectedBackColor : base.BackColor))
		{
			using Pen pen = new Pen(base.Selected ? base.SelectedDarkBackColor : base.DarkBackColor);
			pen.DashStyle = DashStyle.Dash;
			Rectangle absoluteBounds = base.AbsoluteBounds;
			Point[] points = new Point[7]
			{
				new Point(absoluteBounds.Left + base.Adapter.GridSize / 2, (absoluteBounds.Top + absoluteBounds.Bottom) / 2),
				new Point(absoluteBounds.Left, absoluteBounds.Top),
				new Point(absoluteBounds.Right - base.Adapter.GridSize / 2, absoluteBounds.Top),
				new Point(absoluteBounds.Right, (absoluteBounds.Top + absoluteBounds.Bottom) / 2),
				new Point(absoluteBounds.Right - base.Adapter.GridSize / 2, absoluteBounds.Bottom),
				new Point(absoluteBounds.Left, absoluteBounds.Bottom),
				new Point(absoluteBounds.Left + base.Adapter.GridSize / 2, (absoluteBounds.Top + absoluteBounds.Bottom) / 2)
			};
			e.Graphics.FillPolygon(brush, points);
			if (base.GroupEnabled || base.Selected)
			{
				pen.Width = 2f;
			}
			e.Graphics.DrawPolygon(pen, points);
			e.Graphics.DrawLine(Pens.Black, absoluteBounds.Left, (absoluteBounds.Top + absoluteBounds.Bottom) / 2, absoluteBounds.Left + base.Adapter.GridSize / 2 - 1, (absoluteBounds.Top + absoluteBounds.Bottom) / 2);
		}
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		DrawMessageIndications(e.Graphics);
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
