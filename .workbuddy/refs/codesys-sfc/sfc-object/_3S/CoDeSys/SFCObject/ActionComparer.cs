using System.Collections.Generic;

namespace _3S.CoDeSys.SFCObject;

internal class ActionComparer : IComparer<ISFCActionAssociation>
{
	private static ActionComparer _default = new ActionComparer();

	public static ActionComparer Default => _default;

	public int Compare(ISFCActionAssociation aaA, ISFCActionAssociation aaB)
	{
		if (aaA != null && aaB != null)
		{
			return Common.GetIdentifier(((ISFCElement)aaA).Name).CompareTo(Common.GetIdentifier(((ISFCElement)aaB).Name));
		}
		return 0;
	}
}
