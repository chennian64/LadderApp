using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCStepTextCell : SFCParentMonitoringTextCell
{
	public SFCStepTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
		{
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val2 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
			if (bAlternative)
			{
				ISFCElement val3 = FindPredecessor((ISFCItem)(object)val2);
				if (val3 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val3).Id);
				}
				break;
			}
			return base.Adapter.GetCell(((ISFCItem)val2).Id);
		}
		case GfxDirection.Down:
		{
			ISFCElement element3 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCStep val4 = (ISFCStep)(object)((element3 is ISFCStep) ? element3 : null);
			if (bAlternative)
			{
				ISFCElement val5 = FindSuccessor((ISFCItem)(object)val4);
				if (val5 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val5).Id);
				}
				break;
			}
			if (Common.GetIdentifier(val4.EntryAction.Value.Value).Length > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val4.EntryAction).Id);
			}
			if (Common.GetIdentifier(val4.ExitAction.Value.Value).Length > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val4.ExitAction).Id);
			}
			bool bSibling = false;
			ISFCElement val6 = FindSuccessor((ISFCItem)(object)val4, out bSibling);
			if (val6 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val6).Id, (!bSibling) ? 1 : 0);
			}
			break;
		}
		case GfxDirection.Right:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.Item.IdParent);
			ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			if (val.ActionCount > 0)
			{
				return base.Adapter.GetCell(((ISFCItem)val.GetActionAssociation(0)).Id);
			}
			break;
		}
		}
		return null;
	}
}
