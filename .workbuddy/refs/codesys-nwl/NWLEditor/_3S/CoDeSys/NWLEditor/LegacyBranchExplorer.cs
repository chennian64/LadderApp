using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class LegacyBranchExplorer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetwork _inw;

	private LegacyBranchInfo[] _aebi;

	private long _idNetworkItem;

	private int _iNetworkItem;

	internal LegacyBranchInfo[] BranchInfo => _aebi;

	public LegacyBranchExplorer(INetwork inw)
	{
		_inw = inw;
		int num = 0;
		for (int i = 0; i < _inw.NetworkItemCount; i++)
		{
			if (_inw.GetSplitPoint(i) != null)
			{
				num++;
			}
		}
		if (num == 0)
		{
			return;
		}
		_aebi = new LegacyBranchInfo[num];
		num = 0;
		for (int j = 0; j < _inw.NetworkItemCount; j++)
		{
			IOperand splitPoint = _inw.GetSplitPoint(j);
			if (splitPoint != null)
			{
				_aebi[num] = new LegacyBranchInfo();
				_aebi[num]._stName = splitPoint.OperandExpr;
				_aebi[num]._opFrom = new LList<IOperand>();
				_aebi[num]._index = j;
				_aebi[num]._stReplaceOperand = null;
				_aebi[num]._ibtSource = null;
				_aebi[num]._ibtDestination = new LList<IBoxTree>();
				_aebi[num]._idSourceNetworkItem = 0L;
				_aebi[num]._iSourceSubnetwork = 0;
				num++;
			}
		}
		for (_iNetworkItem = 0; _iNetworkItem < _inw.NetworkItemCount; _iNetworkItem++)
		{
			IBoxTree tree = _inw.GetTree(_iNetworkItem);
			if (tree != null)
			{
				_idNetworkItem = ((INWLItem)tree).Id;
				tree.Visit((IBoxTreeVisitor)(object)this);
				IBoxTreeAssign val = (IBoxTreeAssign)(object)((tree is IBoxTreeAssign) ? tree : null);
				if (val != null && val.RValue is IBoxTreeOperand && val.Outputs.List.Length == 1 && val.Outputs.List[0] != null && val.Outputs.List[0].OperandExpr != null)
				{
					LegacyBranchInfo branchInfoByName = GetBranchInfoByName(val.Outputs.List[0].OperandExpr);
					if (branchInfoByName != null)
					{
						IBoxTree rValue = val.RValue;
						IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((rValue is IBoxTreeOperand) ? rValue : null);
						branchInfoByName._stReplaceOperand = val2.Operand.OperandExpr;
					}
				}
			}
		}
	}

	public void UpdateIndexes(int iNetworkItemToDelete)
	{
		for (int i = 0; i < _aebi.Length; i++)
		{
			if (_aebi[i]._index != -1)
			{
				if (iNetworkItemToDelete < _aebi[i]._index)
				{
					_aebi[i]._index--;
				}
				else if (iNetworkItemToDelete == _aebi[i]._index)
				{
					_aebi[i]._index = -1;
				}
			}
		}
	}

	private LegacyBranchInfo GetBranchInfoByName(string stName)
	{
		for (int i = 0; i < _aebi.Length; i++)
		{
			if (stName == _aebi[i]._stName)
			{
				return _aebi[i];
			}
		}
		return null;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		GetBranchInfoByName(ibto.Operand.OperandExpr)?._opFrom.Add(ibto.Operand);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		if (ibtb == null)
		{
			return;
		}
		IOperand[] list = ibtb.Outputs.List;
		foreach (IOperand val in list)
		{
			if (val != null)
			{
				LegacyBranchInfo branchInfoByName = GetBranchInfoByName(val.OperandExpr);
				if (branchInfoByName != null)
				{
					branchInfoByName._iopTo = val;
					branchInfoByName._ibtSource = (IBoxTree)(object)ibtb;
					branchInfoByName._idSourceNetworkItem = _idNetworkItem;
					branchInfoByName._iSourceSubnetwork = _iNetworkItem;
				}
			}
		}
		IBoxTree[] inputItemList = ibtb.InputItemList;
		for (int j = 0; j < inputItemList.Length; j++)
		{
			IBoxTree obj = inputItemList[j];
			IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((obj is IBoxTreeOperand) ? obj : null);
			if (val2 != null)
			{
				IOperand operand = val2.Operand;
				if (operand != null)
				{
					LegacyBranchInfo branchInfoByName2 = GetBranchInfoByName(operand.OperandExpr);
					if (branchInfoByName2 != null)
					{
						branchInfoByName2._ibtDestination.Add((IBoxTree)(object)ibtb);
						branchInfoByName2.AddDestination(_iNetworkItem);
					}
				}
			}
			inputItemList[j].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		IOperand[] list = ibta.Outputs.List;
		foreach (IOperand val in list)
		{
			if (val == null)
			{
				continue;
			}
			LegacyBranchInfo branchInfoByName = GetBranchInfoByName(val.OperandExpr);
			if (branchInfoByName != null)
			{
				branchInfoByName._iopTo = val;
				if (ibta.Outputs.List.Length > 1)
				{
					branchInfoByName._ibtSource = (IBoxTree)(object)ibta;
				}
				else
				{
					branchInfoByName._ibtSource = ibta.RValue;
				}
				branchInfoByName._idSourceNetworkItem = _idNetworkItem;
				branchInfoByName._iSourceSubnetwork = _iNetworkItem;
			}
		}
		IBoxTree rValue = ibta.RValue;
		IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((rValue is IBoxTreeOperand) ? rValue : null);
		if (val2 != null)
		{
			IOperand operand = val2.Operand;
			if (operand != null)
			{
				LegacyBranchInfo branchInfoByName2 = GetBranchInfoByName(operand.OperandExpr);
				if (branchInfoByName2 != null)
				{
					branchInfoByName2._ibtDestination.Add((IBoxTree)(object)ibta);
					branchInfoByName2.AddDestination(_iNetworkItem);
				}
			}
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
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
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
	}
}
