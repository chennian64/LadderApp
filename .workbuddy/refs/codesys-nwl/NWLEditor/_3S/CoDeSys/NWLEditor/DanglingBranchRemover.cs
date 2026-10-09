using System.Collections.Generic;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class DanglingBranchRemover : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetwork _inw;

	private LDictionary<int, BranchInformation> _branches;

	private int _iSubNetwork;

	public DanglingBranchRemover(INetwork inw)
	{
		_inw = inw;
		BranchExplorer branchExplorer = new BranchExplorer(_inw);
		_branches = branchExplorer.Branches;
		for (_iSubNetwork = 0; _iSubNetwork < _inw.NetworkItemCount; _iSubNetwork++)
		{
			IBoxTree tree = _inw.GetTree(_iSubNetwork);
			if (tree != null)
			{
				tree.Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		if (ibto.Operand.OperandExpr.Length <= 4 || !(ibto.Operand.OperandExpr.Substring(0, 3) == "_B0"))
		{
			return;
		}
		for (int i = 0; i < _inw.NetworkItemCount; i++)
		{
			IOperand splitPoint = _inw.GetSplitPoint(i);
			if (splitPoint != null && splitPoint.OperandExpr == ibto.Operand.OperandExpr)
			{
				return;
			}
		}
		ibto.Operand.OperandExpr = "???";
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
		bool flag = false;
		if (_branches != null)
		{
			foreach (KeyValuePair<int, BranchInformation> branch in _branches)
			{
				if (branch.Key == ibtdm.VarId)
				{
					flag = true;
					break;
				}
			}
		}
		if (!flag)
		{
			_inw.RemoveNetworkItem(_iSubNetwork);
		}
		else if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
		}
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
