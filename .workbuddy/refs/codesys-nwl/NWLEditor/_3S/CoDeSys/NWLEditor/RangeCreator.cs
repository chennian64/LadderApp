#define DEBUG
using System;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class RangeCreator : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private IBoxTree _ibtRange;

	private INetwork _inwRange;

	private IBoxTree _ibtLast;

	private IBoxTree _ibtRangeParent;

	private NWLCurrentSelection _nwlcursel;

	private bool _bForceSelection;

	private bool _bTopLevel = true;

	private LDictionary<int, BranchInformation> _branches;

	private LHashSet<long> _implicitlyAddedOperands = new LHashSet<long>();

	private INetwork _inw;

	private IAdapter _adapter;

	private NWLDisplayMode _dmView = (NWLDisplayMode)1;

	public IBoxTree RangeParent => _ibtRangeParent;

	public IBoxTree TreeRange => _ibtRange;

	public INetwork NetworkRange => _inwRange;

	public RangeCreator(NWLCurrentSelection nwlcursel, IAdapter adapter, NWLDisplayMode view)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		_nwlcursel = nwlcursel;
		_ibtRangeParent = null;
		_adapter = adapter;
		_dmView = view;
		if (_nwlcursel.CurrentNetwork == null || !(_nwlcursel.WorkObject is INWLItem) || _nwlcursel.WorkObject is INetwork)
		{
			return;
		}
		_inw = _nwlcursel.CurrentNetwork;
		BranchExplorer branchExplorer = new BranchExplorer(_inw);
		_branches = branchExplorer.Branches;
		if (_branches != null)
		{
			_inwRange = Create(_inw);
			int initialSubnetwork = branchExplorer.InitialSubnetwork;
			Debug.Assert(initialSubnetwork > -1);
			int outputBranch = Common.GetOutputBranch(_branches, initialSubnetwork);
			Debug.Assert(outputBranch != -1);
			BranchInformation branchInformation = _branches[outputBranch];
			_ = branchInformation.Source;
			_inw.GetTree(initialSubnetwork).Visit((IBoxTreeVisitor)(object)this);
			_inwRange.AppendTree(_ibtRange);
			ProcessDestinations(branchInformation);
			Common.NormalizeNetwork(_inwRange);
			if (_inwRange.NetworkItemCount == 1)
			{
				_ibtRange = _inwRange.GetTree(0);
				if (_ibtRange is IBoxTreeDemux)
				{
					ref IBoxTree ibtRange = ref _ibtRange;
					IBoxTree ibtRange2 = _ibtRange;
					ibtRange = ((IBoxTreeDemux)((ibtRange2 is IBoxTreeDemux) ? ibtRange2 : null)).Input;
				}
				_inwRange = null;
			}
		}
		else
		{
			IBoxTree tree = _inw.GetTree(_nwlcursel.IndexNetworkItem);
			if (tree != null)
			{
				tree.Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	private void ProcessDestinations(BranchInformation branchInformation)
	{
		Debug.Assert(branchInformation != null);
		int[] destinations = branchInformation.Destinations;
		foreach (int num in destinations)
		{
			if (HasSelectedSuccessorSubnetworks(num))
			{
				_ibtRange = null;
				_ibtLast = null;
				_inw.GetTree(num).Visit((IBoxTreeVisitor)(object)this);
				_inwRange.AppendTree(_ibtRange);
				BranchInformation outputBranchBySource = Common.GetOutputBranchBySource(_branches, num);
				if (outputBranchBySource != null)
				{
					ProcessDestinations(outputBranchBySource);
				}
			}
		}
	}

	private bool HasSelectedSuccessorSubnetworks(int nSubNetwork)
	{
		Debug.Assert(_branches != null);
		if (_nwlcursel.SelectedNetworkItems.Contains(nSubNetwork))
		{
			return true;
		}
		if (nSubNetwork < _inw.NetworkItemCount)
		{
			int outputBranch = Common.GetOutputBranch(_branches, nSubNetwork);
			if (outputBranch != -1)
			{
				int[] destinations = _branches[outputBranch].Destinations;
				foreach (int nSubNetwork2 in destinations)
				{
					if (HasSelectedSuccessorSubnetworks(nSubNetwork2))
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	private bool IsSelected(INWLItem item)
	{
		for (int i = 0; i < _nwlcursel.SelectedItems.Length; i++)
		{
			if (item.Id == _nwlcursel.SelectedItems[i].Id)
			{
				return true;
			}
		}
		return false;
	}

	private bool HasSelection(IBoxTree ibt)
	{
		if (ibt == null)
		{
			return false;
		}
		if (IsSelected((INWLItem)(object)ibt))
		{
			return true;
		}
		if (ibt.IsOperand())
		{
			return false;
		}
		if (ibt is IBoxTreeBox)
		{
			IBoxTree[] inputItemList = ((IBoxTreeBox)((ibt is IBoxTreeBox) ? ibt : null)).InputItemList;
			for (int i = 0; i < inputItemList.Length; i++)
			{
				if (HasSelection(inputItemList[i]))
				{
					return true;
				}
			}
		}
		else if (ibt is IBoxTreeAssign)
		{
			IBoxTreeAssign val = (IBoxTreeAssign)(object)((ibt is IBoxTreeAssign) ? ibt : null);
			if (val != null)
			{
				if (HasSelection(val.RValue))
				{
					return true;
				}
				for (int j = 0; j < val.Outputs.List.Length; j++)
				{
					if (IsSelected((INWLItem)(object)val.Outputs.List[j]))
					{
						return true;
					}
				}
			}
		}
		else
		{
			if (ibt is IBoxTreeDemux)
			{
				IBoxTreeDemux val2 = (IBoxTreeDemux)(object)((ibt is IBoxTreeDemux) ? ibt : null);
				Debug.Assert(_branches != null);
				if (val2.Input != null)
				{
					return HasSelection(val2.Input);
				}
				return HasSelection(_inw.GetTree(_branches[val2.VarId].Source));
			}
			if (ibt is IBoxTreeParallel)
			{
				IBoxTreeParallel val3 = (IBoxTreeParallel)(object)((ibt is IBoxTreeParallel) ? ibt : null);
				IBoxTree[] trees = val3.Trees;
				foreach (IBoxTree ibt2 in trees)
				{
					if (HasSelection(ibt2))
					{
						return true;
					}
				}
				if (HasSelection(val3.Input))
				{
					return true;
				}
			}
		}
		return false;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		IBoxTree ibtLast = null;
		_bTopLevel = false;
		if (IsSelected((INWLItem)(object)ibto) || _implicitlyAddedOperands.Contains(((INWLItem)ibto).Id))
		{
			ibtLast = Create((IBoxTree)(object)ibto);
		}
		_ibtLast = ibtLast;
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		IBoxTree[] inputItemList = ibtb.InputItemList;
		bool[] array = new bool[inputItemList.Length];
		int num = 0;
		IBoxTree val = null;
		int num2 = _adapter.MainInput(ibtb);
		for (int i = 0; i < inputItemList.Length; i++)
		{
			IBoxTree val2 = inputItemList[i];
			bool flag;
			array[i] = (flag = HasSelection(inputItemList[i]));
			if (flag)
			{
				num++;
			}
			else if ((i != num2 || (int)_dmView != 0 || !val2.IsOperand() || IsSelected((INWLItem)(object)val2)) && val2 != null && val2.IsOperand() && IsSelected((INWLItem)(object)ibtb))
			{
				array[i] = true;
				num++;
				_implicitlyAddedOperands.Add(((INWLItem)val2).Id);
			}
		}
		if (IsSelected((INWLItem)(object)ibtb) || _bForceSelection)
		{
			val = Create((IBoxTree)(object)ibtb);
		}
		if (val == null && num > 1)
		{
			val = Create((IBoxTree)(object)ibtb);
		}
		int num3 = -1;
		_bTopLevel = false;
		IBoxTreeBox obj = ((ibtb is IBoxTreeBox8) ? ibtb : null);
		int? num4 = ((obj != null) ? ((IBoxTreeBox7)obj).MainInputIndex : null);
		if (num4.HasValue)
		{
			num4.GetValueOrDefault();
		}
		for (int num5 = inputItemList.Length - 1; num5 >= 0; num5--)
		{
			if (array[num5])
			{
				if (num3 == -1)
				{
					num3 = num5;
				}
				bool bForceSelection = _bForceSelection;
				_bForceSelection = val != null;
				inputItemList[num5].Visit((IBoxTreeVisitor)(object)this);
				_bForceSelection = bForceSelection;
				if (val != null)
				{
					val.SetInputTree(num5, _ibtLast);
				}
			}
			else if (val != null)
			{
				if (ibtb is IBoxTreeBox4 && ((IBoxTreeBox4)((ibtb is IBoxTreeBox4) ? ibtb : null)).Ordinary)
				{
					IBoxTreeOperand val3 = APEnvironment.CreateBoxTreeOperand();
					val3.Operand.OperandExpr = string.Empty;
					val.SetInputTree(num5, (IBoxTree)(object)val3);
				}
				else
				{
					((IBoxTreeBox)((val is IBoxTreeBox) ? val : null)).RemoveInputItem(num5);
				}
			}
		}
		if (val != null)
		{
			_ibtLast = val;
		}
	}

	private bool IsPresentedAsBox(IBoxTreeBox ibtb)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		if (ibtb != null && _inw is INetwork3)
		{
			if (((INetwork2)(INetwork3)_inw).ImplObj.DefaultViewMode == "Ld" && (ibtb.BoxType == "AND" || ibtb.BoxType == "OR"))
			{
				return false;
			}
			return true;
		}
		return false;
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		IOperand[] list = ibta.Outputs.List;
		bool[] array = new bool[list.Length];
		IBoxTree val = null;
		if (IsSelected((INWLItem)(object)ibta) || (_bForceSelection && !_bTopLevel))
		{
			val = Create((IBoxTree)(object)ibta);
		}
		bool flag = false;
		if (val == null)
		{
			for (int i = 0; i < list.Length; i++)
			{
				bool num = flag;
				bool flag2;
				array[i] = (flag2 = IsSelected((INWLItem)(object)list[i]) || (IsPresentedAsBox((IBoxTreeBox)/*isinst with value type is only supported in some contexts*/) && IsSelected((INWLItem)(object)ibta.RValue)));
				flag = num || flag2;
			}
			if (flag)
			{
				val = Create((IBoxTree)(object)ibta);
				for (int num2 = list.Length - 1; num2 >= 0; num2--)
				{
					if (!array[num2])
					{
						((IBoxTreeAssign)((val is IBoxTreeAssign) ? val : null)).Outputs.RemoveOutputItem(num2);
					}
				}
			}
		}
		_bTopLevel = false;
		if (HasSelection(ibta.RValue))
		{
			bool bForceSelection = _bForceSelection;
			_bForceSelection = val != null;
			ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
			if (val != null && _ibtLast != null)
			{
				val.SetInputTree(0, _ibtLast);
			}
			_bForceSelection = bForceSelection;
		}
		else if (val != null)
		{
			IBoxTreeOperand val2 = APEnvironment.CreateBoxTreeOperand();
			val2.Operand.OperandExpr = string.Empty;
			val.SetInputTree(0, (IBoxTree)(object)val2);
		}
		_ibtLast = val;
	}

	private IBoxTree Create(IBoxTree ibt)
	{
		object obj = (ibt as ICloneable).Clone();
		IBoxTree val = (IBoxTree)((obj is IBoxTree) ? obj : null);
		val.ClearID();
		if (_ibtRange == null)
		{
			_ibtRange = val;
		}
		return val;
	}

	private INetwork Create(INetwork inw)
	{
		object obj = (inw as ICloneable).Clone();
		INetwork val = (INetwork)((obj is INetwork) ? obj : null);
		while (val.NetworkItemCount > 0)
		{
			val.RemoveNetworkItem(0);
		}
		((INWLItem)val).Id = -1L;
		return val;
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		Debug.Assert(_branches != null);
		Debug.Assert(_nwlcursel.SelectedNetworkItems.Count > 0);
		IBoxTree val = null;
		BranchInformation branchInformation = _branches[ibtdm.VarId];
		if (ibtdm.Input != null)
		{
			if (HasSelectedSuccessorSubnetworks(branchInformation.Source))
			{
				val = Create((IBoxTree)(object)ibtdm);
			}
			bool bForceSelection = _bForceSelection;
			_bForceSelection = val != null;
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			_bForceSelection = bForceSelection;
			if (val != null && _ibtLast != null)
			{
				val.SetInputTree(0, _ibtLast);
			}
		}
		else
		{
			val = Create((IBoxTree)(object)ibtdm);
			_ibtLast = val;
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
		IBoxTree val = null;
		if (ibtp.Trees.All(HasSelection))
		{
			val = Create((IBoxTree)(object)ibtp);
		}
		else
		{
			IBoxTree[] trees = ibtp.Trees;
			foreach (IBoxTree val2 in trees)
			{
				if (HasSelection(val2))
				{
					val2.Visit((IBoxTreeVisitor)(object)this);
				}
			}
		}
		if (HasSelection(ibtp.Input))
		{
			IBoxTree ibtLast = _ibtLast;
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			if (val != null && _ibtLast != null)
			{
				val.SetInputTree(0, _ibtLast);
			}
			else if (ibtLast != null)
			{
				IBoxTree obj = ((ibtLast is IBoxTreeBox8) ? ibtLast : null);
				int num = ((obj != null) ? ((IBoxTreeBox7)obj).MainInputIndex : null) ?? 0;
				ibtLast.SetInputTree(num, _ibtLast);
				_ibtLast = ibtLast;
				return;
			}
		}
		else if (val != null)
		{
			val.SetInputTree(0, (IBoxTree)null);
		}
		_ibtLast = val;
	}
}
