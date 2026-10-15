#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCComposerElementCell : CFCBasicElementCell, ICFCComposerElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	public CFCComposerElementCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId, bHasExecutionOrder: true)
	{
	}

	internal override CFCTextCell GetNameTextCell()
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val != null)
		{
			return base.Adapter.GetCellForItem(val.Texts[val.Inputs.Count].Id) as CFCTextCell;
		}
		return null;
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val == null || val.Texts.Count == 0)
		{
			return null;
		}
		ICFCItem obj2 = val.Texts[val.Texts.Count - 1];
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		return base.Adapter.GetCellForItem(((ICFCItem)val2).Id) as CFCTextCell;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		DrawBorder(e.Graphics, absoluteBounds);
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		ICFCItem obj2 = val.Texts[val.Inputs.Count];
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		Debug.Assert(val2 != null);
		GfxCell cellForItem = base.Adapter.GetCellForItem(((ICFCItem)val2).Id);
		Debug.Assert(cellForItem != null);
		Point absoluteLocation = cellForItem.AbsoluteLocation;
		using (Pen pen = new Pen(base.DarkBackColor))
		{
			e.Graphics.DrawLine(pen, absoluteLocation.X - base.Adapter.GridSize / 2, absoluteBounds.Top, absoluteLocation.X - base.Adapter.GridSize / 2, absoluteBounds.Bottom);
		}
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
		DrawBreakpointIfSet(e.Graphics, bOffset: false);
		DrawCurrentStatementIfSet(e.Graphics, bOffset: false);
		DrawExecutionOrder(e.Graphics, bOffset: false);
		DrawMessageIndications(e.Graphics);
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
				ICFCItem obj4 = val.Texts[0];
				ICFCText val4 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
				if (val4.Modifiable)
				{
					return base.Adapter.GetCellForItem(((ICFCItem)val4).Id);
				}
				ICFCItem obj5 = val.Inputs[0];
				ICFCPin val5 = (ICFCPin)(object)((obj5 is ICFCPin) ? obj5 : null);
				return base.Adapter.GetCellForItem(((ICFCItem)val5).Id);
			}
			break;
		case GfxDirection.Right:
		{
			ICFCItem obj3 = val.Outputs[0];
			ICFCPin val3 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
			return base.Adapter.GetCellForItem(((ICFCItem)val3).Id);
		}
		case GfxDirection.Up:
		{
			ICFCItem obj2 = val.Texts[val.Inputs.Count];
			ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			return base.Adapter.GetCellForItem(((ICFCItem)val2).Id);
		}
		}
		return null;
	}

	public override GfxCell GetNeighborCellOfTextCell(CFCTextCell textCell, GfxDirection direction)
	{
		int num = -1;
		bool flag = false;
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		ICFCItem obj2 = base.Adapter.Host.ImplementationObject.Find(textCell.ItemId);
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		int num2 = val.Texts.IndexOf(((ICFCItem)val2).Id);
		if (num2 >= 0 && num2 < val.Inputs.Count)
		{
			num = num2;
		}
		else
		{
			if (num2 != val.Inputs.Count)
			{
				return null;
			}
			flag = true;
		}
		switch (direction)
		{
		case GfxDirection.Left:
			if (num >= 0)
			{
				return base.Adapter.GetCellForItem(val.Inputs[num].Id);
			}
			if (flag)
			{
				return this;
			}
			break;
		case GfxDirection.Right:
			if (num >= 0)
			{
				return this;
			}
			if (flag)
			{
				return base.Adapter.GetCellForItem(val.Inputs[val.Inputs.Count].Id);
			}
			break;
		case GfxDirection.Up:
			if (num >= 1 && num < val.Inputs.Count)
			{
				return base.Adapter.GetCellForItem(val.Texts[num - 1].Id);
			}
			break;
		case GfxDirection.Down:
			if (num >= 0 && num < val.Inputs.Count - 1)
			{
				return base.Adapter.GetCellForItem(val.Texts[num + 1].Id);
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
			return base.Adapter.GetCellForItem(val2.Texts[val2.Inputs.Count].Id) as CFCTextCell;
		}
		return base.Adapter.GetCellForItem(val2.Texts[num].Id) as CFCTextCell;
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
