#define DEBUG
using System.Diagnostics;
using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSelectorElementCell : CFCBasicElementCell, ICFCSelectorElementCell, ICFCBasicElementCell, ICFCCell, IGfxCell
{
	public CFCSelectorElementCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId, bHasExecutionOrder: false)
	{
	}

	internal override CFCTextCell GetNameTextCell()
	{
		return GetTextCellOfSimpleElement();
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		if (val == null || val.Texts.Count == 0)
		{
			return null;
		}
		ICFCItem obj2 = val.Texts[0];
		ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
		return base.Adapter.GetCellForItem(((ICFCItem)val2).Id) as CFCTextCell;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		DrawBorder(e.Graphics, absoluteBounds);
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCItem obj2 = ((obj is ICFCElement) ? obj : null);
		Debug.Assert(obj2 != null);
		ICFCItem obj3 = ((ICFCElement)obj2).Texts[0];
		ICFCText val = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
		Debug.Assert(val != null);
		GfxCell cellForItem = base.Adapter.GetCellForItem(((ICFCItem)val).Id);
		Debug.Assert(cellForItem != null);
		Point absoluteLocation = cellForItem.AbsoluteLocation;
		absoluteLocation.X += cellForItem.Width;
		using (Pen pen = new Pen(base.DarkBackColor))
		{
			e.Graphics.DrawLine(pen, absoluteLocation.X + base.Adapter.GridSize / 2, absoluteBounds.Top, absoluteLocation.X + base.Adapter.GridSize / 2, absoluteBounds.Bottom);
		}
		DrawBookmarkIfSet(e.Graphics, bOffset: false);
		DrawMessageIndications(e.Graphics);
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		switch (direction)
		{
		case GfxDirection.Left:
		case GfxDirection.Up:
		{
			ICFCItem obj4 = val.Texts[0];
			ICFCText val4 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
			return base.Adapter.GetCellForItem(((ICFCItem)val4).Id);
		}
		case GfxDirection.Right:
			if (val.Outputs.Count > 0)
			{
				ICFCItem obj2 = val.Texts[1];
				ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
				if (val2.Modifiable)
				{
					return base.Adapter.GetCellForItem(((ICFCItem)val2).Id);
				}
				ICFCItem obj3 = val.Texts[1];
				ICFCPin val3 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
				return base.Adapter.GetCellForItem(((ICFCItem)val3).Id);
			}
			break;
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
		if (num2 == 0)
		{
			flag = true;
		}
		else
		{
			if (num2 < 1 || num2 > val.Outputs.Count)
			{
				return null;
			}
			num = num2 - 1;
		}
		switch (direction)
		{
		case GfxDirection.Left:
			if (num >= 0)
			{
				return this;
			}
			if (flag)
			{
				return base.Adapter.GetCellForItem(val.Inputs[0].Id);
			}
			break;
		case GfxDirection.Right:
			if (num >= 0)
			{
				return base.Adapter.GetCellForItem(val.Outputs[num].Id);
			}
			if (flag)
			{
				return this;
			}
			break;
		case GfxDirection.Up:
			if (num >= 1 && num < val.Outputs.Count)
			{
				return base.Adapter.GetCellForItem(val.Texts[num].Id);
			}
			break;
		case GfxDirection.Down:
			if (num >= 0 && num < val.Outputs.Count - 1)
			{
				return base.Adapter.GetCellForItem(val.Texts[num + 2].Id);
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
			return base.Adapter.GetCellForItem(val2.Texts[num + 1].Id) as CFCTextCell;
		}
		return base.Adapter.GetCellForItem(val2.Texts[0].Id) as CFCTextCell;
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
