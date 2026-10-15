using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ModificationsClearerVisitor : AbstractCFCItemVisitor
{
	private ICFCItem _item;

	public ModificationsClearerVisitor(ICFCItem item)
	{
		_item = item;
		ICFCItem item2 = _item;
		ClearModification((ICFCModification)(object)((item2 is ICFCModification) ? item2 : null));
	}

	public static void ClearModification(ICFCModification modification)
	{
		if (modification != null)
		{
			modification.Added = false;
			modification.Deleted = false;
			modification.Changed = false;
			modification.Accepted = false;
			modification.DeletedAfter = false;
			modification.DeletedBefore = false;
		}
	}
}
