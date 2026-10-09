using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class SFCBranchTextCell : SFCTextCell
{
	public SFCBranchTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		switch (direction)
		{
		case GfxDirection.Right:
		{
			ISFCElement element3 = base.Adapter.Implementation.GetElement(base.Item.IdParent);
			if (!bAlternative)
			{
				return base.Adapter.GetCell(((ISFCItem)element3).Id);
			}
			break;
		}
		case GfxDirection.Up:
		{
			ISFCElement val3 = FindPredecessor(base.Item);
			if (val3 != null)
			{
				return base.Adapter.GetCell(((ISFCItem)val3).Id);
			}
			break;
		}
		case GfxDirection.Down:
		{
			ISFCElement element = base.Adapter.Implementation.GetElement(base.ItemId);
			ISFCBranch val = (ISFCBranch)(object)((element is ISFCBranch) ? element : null);
			if (val == null)
			{
				break;
			}
			if (bAlternative)
			{
				ISFCElement val2 = FindSuccessor((ISFCItem)(object)val);
				if (val2 != null)
				{
					return base.Adapter.GetCell(((ISFCItem)val2).Id);
				}
			}
			else if (val.SegmentCount > 0)
			{
				ISFCSegment segment = val.GetSegment(0);
				if (((ISFCContainer)segment).Count > 0)
				{
					ISFCElement element2 = (ISFCElement)(object)segment.GetElement(0);
					return base.Adapter.GetCell(((ISFCItem)element2).Id);
				}
			}
			break;
		}
		}
		return null;
	}
}
