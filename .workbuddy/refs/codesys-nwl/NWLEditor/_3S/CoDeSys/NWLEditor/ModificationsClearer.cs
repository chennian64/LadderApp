using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class ModificationsClearer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetwork _inw;

	public ModificationsClearer(INetwork inw)
	{
		_inw = inw;
		INetwork inw2 = _inw;
		ClearModification((IModification)(object)((inw2 is IModification) ? inw2 : null));
		INetworkWithIL val = (INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null);
		if (val != null && val.ILActive)
		{
			for (int i = 0; i < val.ILLineCount; i++)
			{
				IILStatement iLLine = val.GetILLine(i);
				ClearModification((IModification)(object)((iLLine is IModification) ? iLLine : null));
				IOperand operand = iLLine.Operand;
				ClearModification((IModification)(object)((operand is IModification) ? operand : null));
			}
			return;
		}
		for (int j = 0; j < inw.NetworkItemCount; j++)
		{
			IBoxTree tree = inw.GetTree(j);
			if (tree != null)
			{
				tree.Visit((IBoxTreeVisitor)(object)this);
				continue;
			}
			IOperand splitPoint = inw.GetSplitPoint(j);
			ClearModification((IModification)(object)((splitPoint is IModification) ? splitPoint : null));
		}
	}

	public static void ClearModification(IModification modification)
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

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		ClearModification((IModification)(object)((ibto is IModification) ? ibto : null));
		IOperand operand = ibto.Operand;
		ClearModification((IModification)(object)((operand is IModification) ? operand : null));
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		ClearModification((IModification)(object)((ibtb is IModification) ? ibtb : null));
		IOperand instance = ibtb.Instance;
		ClearModification((IModification)(object)((instance is IModification) ? instance : null));
		for (int i = 0; i < ibtb.Outputs.List.Length; i++)
		{
			IOperand obj = ibtb.Outputs.List[i];
			ClearModification((IModification)(object)((obj is IModification) ? obj : null));
		}
		for (int j = 0; j < ibtb.InputItemList.Length; j++)
		{
			ibtb.InputItemList[j].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		ClearModification((IModification)(object)((ibta is IModification) ? ibta : null));
		for (int i = 0; i < ibta.Outputs.List.Length; i++)
		{
			IOperand obj = ibta.Outputs.List[i];
			ClearModification((IModification)(object)((obj is IModification) ? obj : null));
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		ClearModification((IModification)(object)((ibtdm is IModification) ? ibtdm : null));
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		ClearModification((IModification)(object)((ibtt is IModification) ? ibtt : null));
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		ClearModification((IModification)(object)((ibtp is IModification) ? ibtp : null));
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
		IBoxTree[] trees = ibtp.Trees;
		for (int i = 0; i < trees.Length; i++)
		{
			trees[i].Visit((IBoxTreeVisitor)(object)this);
		}
	}
}
