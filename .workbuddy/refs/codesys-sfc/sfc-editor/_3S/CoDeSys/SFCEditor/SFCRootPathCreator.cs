using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCRootPathCreator : ISFCElementVisitor
{
	private ISFCImplementationObject _impl;

	private LList<long> _rootpath = new LList<long>();

	private bool _bNoActions;

	public LList<long> RootPath => _rootpath;

	private void Process(ISFCElement element)
	{
		_rootpath.Insert(0, ((ISFCItem)element).Id);
	}

	private ISFCContainer GetParent(ISFCElement element)
	{
		ISFCElement element2 = _impl.GetElement(((ISFCItem)element).IdParent);
		return (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
	}

	public SFCRootPathCreator(ISFCImplementationObject impl, bool bNoActions)
	{
		_impl = impl;
		_bNoActions = bNoActions;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Process((ISFCElement)(object)sfcsegment);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcsegment);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCElement)(object)sfcbranch);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcbranch);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCElement)(object)sfctrans);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfctrans);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCElement)(object)sfcjump);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcjump);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCElement)(object)sfcstep);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcstep);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		if (!_bNoActions)
		{
			Process((ISFCElement)(object)sfcaa);
		}
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcaa);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCElement)(object)sfcmacro);
		ISFCElement parent = (ISFCElement)(object)GetParent((ISFCElement)(object)sfcmacro);
		if (parent != null)
		{
			parent.Accept((ISFCElementVisitor)(object)this);
		}
	}
}
