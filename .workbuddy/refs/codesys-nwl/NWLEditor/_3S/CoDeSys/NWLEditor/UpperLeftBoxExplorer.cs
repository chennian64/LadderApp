using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class UpperLeftBoxExplorer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	public IBoxTreeBox Result { get; private set; }

	public UpperLeftBoxExplorer(IBoxTree existingTree)
	{
		if (existingTree != null)
		{
			existingTree.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		IBoxTree[] trees = ibtp.Trees;
		for (int i = 0; i < trees.Length; i++)
		{
			trees[i].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		if (ibta != null)
		{
			ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		Result = ibtb;
		if (ibtb != null && ibtb.InputItemList.Length != 0)
		{
			ibtb.InputItemList[0].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
	}
}
