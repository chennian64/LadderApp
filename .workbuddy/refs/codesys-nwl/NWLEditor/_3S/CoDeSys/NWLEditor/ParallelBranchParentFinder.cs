using System;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class ParallelBranchParentFinder : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private IBoxTree _ibtToSearch;

	private IBoxTree _ibtParent;

	private IBoxTree _ibtLastElement;

	public IBoxTree Parent => _ibtParent;

	public IBoxTree LastElement => _ibtLastElement;

	public ParallelBranchParentFinder(IBoxTreeParallel ibtp, int nIndex)
	{
		if (ibtp == null)
		{
			throw new ArgumentNullException("ibtp");
		}
		if (nIndex >= ibtp.Trees.Length)
		{
			throw new IndexOutOfRangeException("nIndex");
		}
		_ibtToSearch = ibtp.Trees[nIndex];
		_ibtToSearch.Visit((IBoxTreeVisitor)(object)this);
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		_ibtParent = (IBoxTree)(object)ibtp;
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		_ibtLastElement = (IBoxTree)(object)ibtt;
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		_ibtLastElement = (IBoxTree)(object)ibto;
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		_ibtParent = (IBoxTree)(object)ibtb;
		if (ibtb.InputItemList.Length != 0)
		{
			ibtb.InputItemList[0].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		_ibtParent = (IBoxTree)(object)ibta;
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}
}
