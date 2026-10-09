using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLBranchConnectorCell : AbstractNWLConnectorCell
{
	public NWLBranchConnectorCell(long lItemId, bool bInput, int nIndex)
		: base(lItemId, bInput, nIndex)
	{
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		if (o != null)
		{
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if (pos == Pos.Inside && base.AcceptsBox && nWLToolBoxItem.IsBox)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsContact && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated))
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsAssignment && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilSet || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.Assignment))
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsJump && nWLToolBoxItem == NWLToolBoxItem.Jump)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsReturn && nWLToolBoxItem == NWLToolBoxItem.Return)
				{
					return true;
				}
				if ((pos == Pos.Up || pos == Pos.Down) && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch))
				{
					return true;
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTree val = (IBoxTree)((o is IBoxTree) ? o : null);
				if (val is IBoxTreeOperand)
				{
					if (pos == Pos.Inside)
					{
						return true;
					}
				}
				else if (val is IBoxTreeBox && pos == Pos.Inside)
				{
					return true;
				}
			}
			else if (o is IOperand && pos == Pos.Inside)
			{
				return true;
			}
		}
		return false;
	}
}
