using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{30124A67-851D-45EB-873A-0374FA1CFA68}")]
[StorageVersion("3.5.0.0")]
public class PageOrientedCFCImplementationObject : AbstractCFCImplementationObject, ICFCSupportsPages
{
	public override string GetPositionText(long position)
	{
		ICFCItem item;
		string positionTextForItem = GetPositionTextForItem(position, out item);
		ICFCElement2 val = (ICFCElement2)(object)((item is ICFCElement2) ? item : null);
		if (val != null && val.OwningPage != null)
		{
			int num = ((ICFCItem)val.OwningPage).OwningList.IndexOf((ICFCItem)(object)val.OwningPage) + 1;
			if (num > 0)
			{
				return $"{positionTextForItem} ({string.Format(Strings.Page, num)})";
			}
		}
		return positionTextForItem;
	}
}
