using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCLeftFatherTextCell : SFCTextCell
{
	public SFCLeftFatherTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Left:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			return base.Adapter.GetCell(((ISFCItem)element).Id);
		}
		case GfxDirection.Down:
		{
			ISFCItem item = base.Item;
			if (bAlternative)
			{
				ISFCElement val3 = (ISFCElement)(object)FindParent(base.Item);
				if (val3 != null)
				{
					item = (ISFCItem)(object)val3;
				}
			}
			ISFCElement val4 = FindSuccessor(item);
			if (val4 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val4).Id);
			}
			break;
		}
		case GfxDirection.Up:
			if (bAlternative)
			{
				ISFCElement val = (ISFCElement)(object)FindParent(base.Item);
				if (val != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val).Id);
				}
			}
			else
			{
				ISFCElement val2 = FindPredecessor(base.Item);
				if (val2 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val2).Id);
				}
			}
			break;
		}
		return null;
	}
}
