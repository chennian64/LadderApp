using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class BoxTreeRangeSelection : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private IBoxTree _ibtRangeParent;

	private int _iStart;

	private int _iEnd;

	private NWLCurrentSelection _nwlcursel;

	public IBoxTree RangeParent => _ibtRangeParent;

	public int StartIndex => _iStart;

	public int EndIndex => _iEnd;

	public BoxTreeRangeSelection(NWLCurrentSelection nwlcursel)
	{
		_nwlcursel = nwlcursel;
		_ibtRangeParent = null;
		if (_nwlcursel.CurrentNetwork != null && _nwlcursel.WorkObject is INWLItem && !(_nwlcursel.WorkObject is INetwork))
		{
			IBoxTree tree = _nwlcursel.CurrentNetwork.GetTree(_nwlcursel.IndexNetworkItem);
			if (tree != null)
			{
				tree.Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	private bool IsSelected(IBoxTree ibt)
	{
		for (int i = 0; i < _nwlcursel.SelectedItems.Length; i++)
		{
			if (((INWLItem)ibt).Id == _nwlcursel.SelectedItems[i].Id)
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
		if (IsSelected(ibt))
		{
			return true;
		}
		if (ibt.IsOperand())
		{
			return false;
		}
		IBoxTreeBox val = (IBoxTreeBox)(object)((ibt is IBoxTreeBox) ? ibt : null);
		if (val != null)
		{
			IBoxTree[] inputItemList = val.InputItemList;
			for (int i = 0; i < inputItemList.Length; i++)
			{
				if (HasSelection(inputItemList[i]))
				{
					return true;
				}
			}
		}
		else if (ibt is IBoxTreeParallel)
		{
			IBoxTreeParallel val2 = (IBoxTreeParallel)(object)((ibt is IBoxTreeParallel) ? ibt : null);
			if (val2.Input != null && HasSelection(val2.Input))
			{
				return true;
			}
			IBoxTree[] trees = val2.Trees;
			foreach (IBoxTree ibt2 in trees)
			{
				if (HasSelection(ibt2))
				{
					return true;
				}
			}
		}
		else
		{
			IBoxTreeAssign val3 = (IBoxTreeAssign)(object)((ibt is IBoxTreeAssign) ? ibt : null);
			if (val3 != null)
			{
				return HasSelection(val3.RValue);
			}
		}
		return false;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		IsSelected((IBoxTree)(object)ibto);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		if (IsSelected((IBoxTree)(object)ibtb))
		{
			return;
		}
		IBoxTree[] inputItemList = ibtb.InputItemList;
		int num = -1;
		int num2 = -1;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			if (HasSelection(inputItemList[i]))
			{
				if (num == -1)
				{
					num = (num2 = i);
				}
				else
				{
					num2 = i;
				}
			}
		}
		if (num != -1)
		{
			if (num != num2 || IsSelected(inputItemList[num]))
			{
				_iStart = num;
				_iEnd = num2;
				_ibtRangeParent = (IBoxTree)(object)ibtb;
			}
			else if (!IsSelected(inputItemList[num]))
			{
				inputItemList[num].Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		if (!IsSelected((IBoxTree)(object)ibta))
		{
			if (IsSelected(ibta.RValue))
			{
				_ibtRangeParent = (IBoxTree)(object)ibta;
				_iStart = (_iEnd = 0);
			}
			else if (HasSelection(ibta.RValue))
			{
				ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
			}
		}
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
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
		if (_ibtRangeParent == null)
		{
			IBoxTree[] trees = ibtp.Trees;
			for (int i = 0; i < trees.Length; i++)
			{
				trees[i].Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}
}
