using System;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLTerminatorConnectorCell : AbstractNWLConnectorCell
{
	public NWLTerminatorConnectorCell()
	{
	}

	public NWLTerminatorConnectorCell(long lItemId)
		: base(lItemId)
	{
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		//IL_017c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0183: Invalid comparison between Unknown and I4
		//IL_0196: Unknown result type (might be due to invalid IL or missing references)
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			IType type;
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if (pos == Pos.Inside && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch) && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && !base.Input && base.AcceptsBranch)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsBox && nWLToolBoxItem.IsBox)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsAssignment && nWLToolBoxItem == NWLToolBoxItem.Assignment)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsCoil && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.CoilSet))
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsContact && base.Boolean.HasValue && base.Boolean.Value && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated))
				{
					return true;
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTree val = (IBoxTree)((o is IBoxTree) ? o : null);
				if (val is IBoxTreeOperand)
				{
					if (pos == Pos.Inside && base.AcceptsContact)
					{
						return true;
					}
				}
				else if (val is IBoxTreeBox && pos == Pos.Inside && base.AcceptsBox)
				{
					return true;
				}
			}
			else if (o is string && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null)
			{
				if ((int)type.Class == 28)
				{
					if (pos == Pos.Inside && base.AcceptsBox)
					{
						return true;
					}
				}
				else if ((int)type.Class == 0 && base.Input && pos == Pos.Inside)
				{
					return true;
				}
			}
		}
		return false;
	}
}
