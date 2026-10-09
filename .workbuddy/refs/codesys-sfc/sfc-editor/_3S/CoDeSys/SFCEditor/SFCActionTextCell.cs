using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCActionTextCell : SFCParentMonitoringTextCell
{
	public SFCActionTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Up:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCActionAssociation val3 = (ISFCActionAssociation)(object)((element is ISFCActionAssociation) ? element : null);
			if (bAlternative)
			{
				return base.Adapter.GetCell(((ISFCItem)val3).IdParent);
			}
			return base.Adapter.GetCell(((ISFCItem)((ISFCElement)val3).Name).Id);
		}
		case GfxDirection.Left:
		{
			ISFCElement element2 = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCActionAssociation val4 = (ISFCActionAssociation)(object)((element2 is ISFCActionAssociation) ? element2 : null);
			if (bAlternative)
			{
				return base.Adapter.GetCell(((ISFCItem)val4).IdParent);
			}
			return base.Adapter.GetCell(((ISFCItem)val4.Qualifier).Id);
		}
		case GfxDirection.Down:
		{
			bool bSibling = false;
			ISFCElement val = FindSuccessor(base.Item, out bSibling);
			if (val == null)
			{
				break;
			}
			if (bSibling)
			{
				ISFCActionAssociation val2 = (ISFCActionAssociation)(object)((val is ISFCActionAssociation) ? val : null);
				if (val2 != null)
				{
					if (bAlternative)
					{
						return base.Adapter.GetCell(((ISFCItem)val2).Id);
					}
					return base.Adapter.GetCell(((ISFCItem)((ISFCElement)val2).Name).Id);
				}
				break;
			}
			return base.Adapter.GetCell(((ISFCItem)val).Id);
		}
		}
		return null;
	}
}
