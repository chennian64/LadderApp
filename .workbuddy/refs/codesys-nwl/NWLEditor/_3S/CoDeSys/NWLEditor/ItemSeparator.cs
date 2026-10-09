#define DEBUG
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class ItemSeparator : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetwork _inw;

	private LList<INWLItem> _list;

	public LList<INWLItem> List => _list;

	public ItemSeparator(INetwork inw)
	{
		_inw = inw;
		_list = new LList<INWLItem>();
		INetworkWithIL val = (INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null);
		if (val != null && val.ILActive)
		{
			for (int i = 0; i < val.ILLineCount; i++)
			{
				IILStatement iLLine = val.GetILLine(i);
				_list.Add((INWLItem)(object)iLLine);
				_list.Add((INWLItem)(object)iLLine.Operand);
			}
			return;
		}
		LDictionary<int, BranchInformation> branches = new BranchExplorer(_inw).Branches;
		if (branches != null)
		{
			foreach (KeyValuePair<int, BranchInformation> item in branches)
			{
				IBoxTree tree = inw.GetTree(item.Value.Source);
				Debug.Assert(tree is IBoxTreeDemux);
				bool flag = true;
				int[] destinations = item.Value.Destinations;
				foreach (int num in destinations)
				{
					inw.GetTree(num).Visit((IBoxTreeVisitor)(object)this);
					if (flag)
					{
						((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).Input.Visit((IBoxTreeVisitor)(object)this);
						flag = false;
					}
				}
			}
			return;
		}
		for (int k = 0; k < inw.NetworkItemCount; k++)
		{
			IBoxTree tree2 = inw.GetTree(k);
			if (tree2 != null)
			{
				tree2.Visit((IBoxTreeVisitor)(object)this);
				continue;
			}
			IOperand splitPoint = inw.GetSplitPoint(k);
			if (splitPoint != null)
			{
				_list.Add((INWLItem)(object)splitPoint);
			}
		}
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		_list.Add((INWLItem)(object)ibto);
		_list.Add((INWLItem)(object)ibto.Operand);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		_list.Add((INWLItem)(object)ibtb);
		if (ibtb.Instance != null)
		{
			_list.Add((INWLItem)(object)ibtb.Instance);
		}
		for (int i = 0; i < ibtb.Outputs.List.Length; i++)
		{
			IOperand val = ibtb.Outputs.List[i];
			if (val != null)
			{
				_list.Add((INWLItem)(object)val);
			}
		}
		for (int j = 0; j < ibtb.InputItemList.Length; j++)
		{
			ibtb.InputItemList[j].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		_list.Add((INWLItem)(object)ibta);
		for (int i = 0; i < ibta.Outputs.List.Length; i++)
		{
			_list.Add((INWLItem)(object)ibta.Outputs.List[i]);
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		_list.Add((INWLItem)(object)ibtdm);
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
		_list.Add((INWLItem)(object)ibtt);
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		_list.Add((INWLItem)(object)ibtp);
		IBoxTree[] trees = ibtp.Trees;
		for (int i = 0; i < trees.Length; i++)
		{
			trees[i].Visit((IBoxTreeVisitor)(object)this);
		}
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}
}
