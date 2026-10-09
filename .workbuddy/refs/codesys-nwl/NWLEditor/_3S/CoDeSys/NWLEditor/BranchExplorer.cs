using System;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BranchExplorer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private LDictionary<int, BranchInformation> _BranchInformations;

	private LDictionary<int, LList<int>> _rootPaths;

	private int _iInitialSubnetwork = -1;

	private int _iSubNetwork;

	private LList<int> listFloatingSubnetworks;

	private bool _bFloatingSubnetwork;

	public LDictionary<int, BranchInformation> Branches
	{
		get
		{
			if (_BranchInformations.Count == 0)
			{
				return null;
			}
			return _BranchInformations;
		}
	}

	public int InitialSubnetwork => _iInitialSubnetwork;

	public int[] FloatingSubnetworks
	{
		get
		{
			if (listFloatingSubnetworks == null)
			{
				return null;
			}
			return listFloatingSubnetworks.ToArray();
		}
	}

	public LList<BranchInformation> SortedList
	{
		get
		{
			LList<BranchInformation> lList = new LList<BranchInformation>();
			if (_BranchInformations != null)
			{
				int outputBranch = Common.GetOutputBranch(_BranchInformations, _iInitialSubnetwork);
				if (outputBranch != -1)
				{
					BranchInformation branchInformation = _BranchInformations[outputBranch];
					lList.Add(branchInformation);
					AddDestinations(lList, branchInformation);
				}
			}
			return lList;
		}
	}

	public LDictionary<int, LList<int>> RootPaths => _rootPaths;

	public BranchExplorer(INetwork inw)
	{
		_BranchInformations = new LDictionary<int, BranchInformation>();
		for (int i = 0; i < inw.NetworkItemCount; i++)
		{
			IBoxTree tree = inw.GetTree(i);
			IBoxTreeDemux val = (IBoxTreeDemux)(object)((tree is IBoxTreeDemux) ? tree : null);
			if (val != null && val.Input != null)
			{
				BranchInformation value = new BranchInformation
				{
					Source = i
				};
				_BranchInformations[val.VarId] = value;
			}
		}
		for (_iSubNetwork = 0; _iSubNetwork < inw.NetworkItemCount; _iSubNetwork++)
		{
			IBoxTree tree2 = inw.GetTree(_iSubNetwork);
			if (tree2 != null)
			{
				_bFloatingSubnetwork = true;
				IBoxTreeDemux val2 = (IBoxTreeDemux)(object)((tree2 is IBoxTreeDemux) ? tree2 : null);
				if (val2 != null)
				{
					_bFloatingSubnetwork = false;
					BranchInformation value2;
					if (val2.Input != null)
					{
						val2.Input.Visit((IBoxTreeVisitor)(object)this);
					}
					else if (_BranchInformations.TryGetValue(val2.VarId, out value2))
					{
						value2.AddDestination(_iSubNetwork);
					}
				}
				else
				{
					tree2.Visit((IBoxTreeVisitor)(object)this);
				}
			}
			if (_bFloatingSubnetwork)
			{
				if (listFloatingSubnetworks == null)
				{
					listFloatingSubnetworks = new LList<int>();
				}
				listFloatingSubnetworks.Add(_iSubNetwork);
			}
		}
		if (_BranchInformations == null)
		{
			return;
		}
		_rootPaths = new LDictionary<int, LList<int>>();
		for (int j = 0; j < inw.NetworkItemCount; j++)
		{
			LList<int> lList = new LList<int>();
			if (Common.GetInputBranch(_BranchInformations, j) == -1 && _iInitialSubnetwork == -1)
			{
				_iInitialSubnetwork = j;
				lList.Add(-1);
			}
			else
			{
				CollectInputs(_BranchInformations, j, lList);
			}
			_rootPaths.Add(j, lList);
		}
	}

	private void CollectInputs(LDictionary<int, BranchInformation> branches, int nSubnetwork, LList<int> list)
	{
		BranchInformation inputBranchBySource = Common.GetInputBranchBySource(branches, nSubnetwork);
		if (inputBranchBySource != null)
		{
			int source = inputBranchBySource.Source;
			CollectInputs(branches, source, list);
			list.Add(source);
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			throw new Exception("Non-toplevel demux may not have source");
		}
		_bFloatingSubnetwork = false;
		if (_BranchInformations.TryGetValue(ibtdm.VarId, out var value))
		{
			value.AddDestination(_iSubNetwork);
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		IBoxTree[] inputItemList = ibtb.InputItemList;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			inputItemList[i].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	private void AddDestinations(LList<BranchInformation> list, BranchInformation branch)
	{
		int[] destinations = branch.Destinations;
		foreach (int nSubNetwork in destinations)
		{
			int outputBranch = Common.GetOutputBranch(_BranchInformations, nSubNetwork);
			if (outputBranch != -1)
			{
				BranchInformation branchInformation = _BranchInformations[outputBranch];
				list.Add(branchInformation);
				AddDestinations(list, branchInformation);
			}
		}
	}
}
