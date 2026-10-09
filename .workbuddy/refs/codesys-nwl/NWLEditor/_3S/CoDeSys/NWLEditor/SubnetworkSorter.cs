#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class SubnetworkSorter
{
	private INetwork _inw;

	private LDictionary<int, BranchInformation> _branchInformations;

	private int[] _sortIndices;

	private int iWalker;

	public SubnetworkSorter(INetwork inw)
	{
		_inw = inw;
	}

	public INetwork GetSortedNetwork()
	{
		ICloneable obj = _inw as ICloneable;
		Debug.Assert(obj != null);
		object obj2 = obj.Clone();
		INetwork val = (INetwork)((obj2 is INetwork) ? obj2 : null);
		while (val.NetworkItemCount > 0)
		{
			val.RemoveNetworkItem(0);
		}
		int networkItemCount = _inw.NetworkItemCount;
		_sortIndices = new int[networkItemCount];
		BranchExplorer branchExplorer = new BranchExplorer(_inw);
		_branchInformations = branchExplorer.Branches;
		if (_branchInformations != null)
		{
			iWalker = 0;
			BranchInformation outputBranchBySource = Common.GetOutputBranchBySource(_branchInformations, iWalker);
			if (outputBranchBySource != null)
			{
				_sortIndices[iWalker++] = branchExplorer.InitialSubnetwork;
				ProcessBranch(outputBranchBySource);
			}
			for (int i = 0; i < networkItemCount; i++)
			{
				int num = _sortIndices[i];
				IBoxTree tree = _inw.GetTree(num);
				val.AppendTree(tree);
			}
		}
		return val;
	}

	private void ProcessBranch(BranchInformation branchInformation)
	{
		int[] destinations = branchInformation.Destinations;
		foreach (int num in destinations)
		{
			_sortIndices[iWalker++] = num;
			BranchInformation outputBranchBySource = Common.GetOutputBranchBySource(_branchInformations, num);
			if (outputBranchBySource != null)
			{
				ProcessBranch(outputBranchBySource);
			}
		}
	}
}
