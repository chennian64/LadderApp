using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class BranchParentFinder : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private IBoxTree _ibtParent;

	private int _nIndexInParent = -1;

	public IBoxTree Parent => _ibtParent;

	public int IndexInParent => _nIndexInParent;

	public void VisitOperand(IBoxTreeOperand ibto)
	{
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		IBoxTree[] inputItemList = ibtb.InputItemList;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			if (inputItemList[i] is IBoxTreeDemux)
			{
				_ibtParent = (IBoxTree)(object)ibtb;
				_nIndexInParent = i;
				break;
			}
			inputItemList[i].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		if (ibta.RValue is IBoxTreeDemux)
		{
			_ibtParent = (IBoxTree)(object)ibta;
		}
		else
		{
			ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			if (ibtdm.Input is IBoxTreeDemux)
			{
				_ibtParent = (IBoxTree)(object)ibtdm;
			}
			else
			{
				ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		if (ibtp.Input != null)
		{
			if (ibtp.Input is IBoxTreeDemux)
			{
				_ibtParent = (IBoxTree)(object)ibtp;
				_nIndexInParent = -1;
			}
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}
}
