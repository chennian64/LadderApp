using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLOperandConnectorCell : AbstractNWLConnectorCell
{
	public NWLOperandConnectorCell(long lItemId, bool bInput, int nIndex)
		: base(lItemId, bInput, nIndex)
	{
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null && o is IToolBoxItem)
		{
			if (!(o is NWLToolBoxItem nWLToolBoxItem))
			{
				return false;
			}
			if (pos == Pos.Inside && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch) && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && !base.Input && base.AcceptsBranch)
			{
				return true;
			}
		}
		return false;
	}
}
