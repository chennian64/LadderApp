using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCMacroTextCell : SFCParentMonitoringTextCell
{
	public SFCMacroTextCell(SFCGfxAdapter adapter)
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
			if (bAlternative)
			{
				ISFCElement val2 = FindPredecessor((ISFCItem)(object)element2);
				if (val2 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val2).Id);
				}
				break;
			}
			return base.Adapter.GetCell(((ISFCItem)element2).Id);
		}
		case GfxDirection.Down:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			bool bSibling = false;
			ISFCElement val = FindSuccessor((ISFCItem)(object)element, out bSibling);
			if (val != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val).Id, (!bSibling) ? 1 : 0);
			}
			break;
		}
		}
		return null;
	}
}
