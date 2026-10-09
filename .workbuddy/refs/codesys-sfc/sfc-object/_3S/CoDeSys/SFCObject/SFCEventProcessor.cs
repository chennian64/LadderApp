using System;

namespace _3S.CoDeSys.SFCObject;

internal class SFCEventProcessor : ISFCElementVisitor
{
	private SFCElementEventHandler _ehAdded;

	private SFCElementEventHandler _ehRemoved;

	private SFCItemIdChangedEventHandler _ehIdChanged;

	private SFCAttributeEventHandler _ehAttributeAdded;

	private SFCAttributeValueChangedEventHandler _ehValueChanged;

	private bool _bAttach;

	public SFCEventProcessor(SFCElementEventHandler ehAdded, SFCElementEventHandler ehRemoved, SFCItemIdChangedEventHandler ehIdChanged, SFCAttributeEventHandler ehAttributeAdded, SFCAttributeValueChangedEventHandler ehValueChanged, bool bAttach)
	{
		_ehAdded = ehAdded;
		_ehRemoved = ehRemoved;
		_ehIdChanged = ehIdChanged;
		_ehAttributeAdded = ehAttributeAdded;
		_ehValueChanged = ehValueChanged;
		_bAttach = bAttach;
	}

	private void ProcessElement(ISFCElement element)
	{
		ISFCElement obj = ((element is ISFCContainer) ? element : null);
		SFCContainer sFCContainer = obj as SFCContainer;
		if (obj != null && sFCContainer == null)
		{
			throw new InvalidOperationException("Container element has an invalid implementation type");
		}
		if (sFCContainer != null)
		{
			if (_bAttach)
			{
				sFCContainer.AttachToElementAdded(_ehAdded);
				sFCContainer.AttachToElementRemoved(_ehRemoved);
			}
			else
			{
				sFCContainer.DetachFromElementAdded(_ehAdded);
				sFCContainer.DetachFromElementRemoved(_ehRemoved);
			}
		}
		if (_bAttach)
		{
			((ISFCAttributeContainer)element).AttributeAdded += _ehAttributeAdded;
		}
		else
		{
			((ISFCAttributeContainer)element).AttributeAdded -= _ehAttributeAdded;
		}
	}

	private void ProcessItem(ISFCItem sfcitem)
	{
		if (_bAttach)
		{
			sfcitem.IdChanged += _ehIdChanged;
		}
		else
		{
			sfcitem.IdChanged -= _ehIdChanged;
		}
	}

	private void ProcessAttribute(ISFCAttribute attribute)
	{
		if (_bAttach)
		{
			attribute.ValueChanged += _ehValueChanged;
		}
		else
		{
			attribute.ValueChanged -= _ehValueChanged;
		}
	}

	private void ProcessAttributes(ISFCAttribute[] attributes)
	{
		if (attributes != null)
		{
			foreach (ISFCAttribute val in attributes)
			{
				ProcessItem((ISFCItem)(object)val);
				ProcessAttribute(val);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		ProcessElement((ISFCElement)(object)sfcbranch);
		ProcessItem((ISFCItem)(object)sfcbranch);
		ProcessAttributes(((ISFCAttributeContainer)sfcbranch).Attributes);
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		ProcessElement((ISFCElement)(object)sfctrans);
		ProcessItem((ISFCItem)(object)sfctrans);
		ProcessAttributes(((ISFCAttributeContainer)sfctrans).Attributes);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		ProcessElement((ISFCElement)(object)sfcsegment);
		ProcessItem((ISFCItem)(object)sfcsegment);
		ProcessAttributes(((ISFCAttributeContainer)sfcsegment).Attributes);
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		ProcessElement((ISFCElement)(object)sfcstep);
		ProcessItem((ISFCItem)(object)sfcstep);
		ProcessAttributes(((ISFCAttributeContainer)sfcstep).Attributes);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		ProcessElement((ISFCElement)(object)sfcaa);
		ProcessItem((ISFCItem)(object)sfcaa);
		ProcessAttributes(((ISFCAttributeContainer)sfcaa).Attributes);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		ProcessElement((ISFCElement)(object)sfcjump);
		ProcessItem((ISFCItem)(object)sfcjump);
		ProcessAttributes(((ISFCAttributeContainer)sfcjump).Attributes);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		ProcessElement((ISFCElement)(object)sfcmacro);
		ProcessItem((ISFCItem)(object)sfcmacro);
		ProcessAttributes(((ISFCAttributeContainer)sfcmacro).Attributes);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
