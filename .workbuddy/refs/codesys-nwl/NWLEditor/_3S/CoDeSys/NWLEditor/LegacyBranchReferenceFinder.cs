using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class LegacyBranchReferenceFinder : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetwork _inw;

	private int _indexHighestBranchReferenced;

	internal int HighestBranchIndex => _indexHighestBranchReferenced;

	public LegacyBranchReferenceFinder(INetwork inw)
	{
		_inw = inw;
		_indexHighestBranchReferenced = -1;
	}

	private int GetBranchIndexByName(string stName)
	{
		for (int i = 0; i < _inw.NetworkItemCount; i++)
		{
			IOperand splitPoint = _inw.GetSplitPoint(i);
			if (splitPoint != null && stName == splitPoint.OperandExpr)
			{
				if (_indexHighestBranchReferenced <= i)
				{
					_indexHighestBranchReferenced = i;
				}
				return i;
			}
		}
		return -1;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		GetBranchIndexByName(ibto.Operand.OperandExpr);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		if (ibtb != null)
		{
			IBoxTree[] inputItemList = ibtb.InputItemList;
			for (int i = 0; i < inputItemList.Length; i++)
			{
				inputItemList[i].Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
	}
}
