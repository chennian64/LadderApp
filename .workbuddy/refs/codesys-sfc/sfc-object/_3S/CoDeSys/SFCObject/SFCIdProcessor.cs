using System;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

internal class SFCIdProcessor : ISFCElementVisitor
{
	private IUniqueIdGenerator _idGen;

	private SFCIdProcessorMode _mode;

	private ISFCImplementationObject _impl;

	public SFCIdProcessor(ISFCImplementationObject impl, IUniqueIdGenerator idGen, SFCIdProcessorMode mode)
	{
		_idGen = idGen;
		_mode = mode;
		_impl = impl;
	}

	private void Process(ISFCItem sfcitem)
	{
		if (!(sfcitem is SFCItem sFCItem))
		{
			throw new ArgumentException("sfcitem", "sfcitem is not an SFCItem");
		}
		switch (_mode)
		{
		case SFCIdProcessorMode.AddNewIds:
			if (sFCItem.Id == -1 || _impl.FindItem(sFCItem.Id) != null || sFCItem.Id == sFCItem.IdParent)
			{
				sFCItem.Id = _idGen.GetNext(true);
			}
			else if (sFCItem.Id != -1)
			{
				_idGen.Use(sFCItem.Id);
			}
			break;
		case SFCIdProcessorMode.AddIds:
			if (sFCItem.Id == -1)
			{
				sFCItem.Id = _idGen.GetNext(true);
			}
			break;
		case SFCIdProcessorMode.InitIds:
			sFCItem.Id = _idGen.GetNext(true);
			break;
		case SFCIdProcessorMode.InitIdGenerator:
			if (sFCItem.Id != -1)
			{
				_idGen.Use(sFCItem.Id);
			}
			break;
		}
	}

	private void Process(ISFCAttribute[] attributes)
	{
		if (attributes != null)
		{
			foreach (ISFCAttribute sfcitem in attributes)
			{
				Process((ISFCItem)(object)sfcitem);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCItem)(object)sfcbranch);
		Process(((ISFCAttributeContainer)sfcbranch).Attributes);
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCItem)(object)sfctrans);
		Process(((ISFCAttributeContainer)sfctrans).Attributes);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Process((ISFCItem)(object)sfcsegment);
		Process(((ISFCAttributeContainer)sfcsegment).Attributes);
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCItem)(object)sfcstep);
		Process(((ISFCAttributeContainer)sfcstep).Attributes);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCItem)(object)sfcaa);
		Process(((ISFCAttributeContainer)sfcaa).Attributes);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCItem)(object)sfcjump);
		Process(((ISFCAttributeContainer)sfcjump).Attributes);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCItem)(object)sfcmacro);
		Process(((ISFCAttributeContainer)sfcmacro).Attributes);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
