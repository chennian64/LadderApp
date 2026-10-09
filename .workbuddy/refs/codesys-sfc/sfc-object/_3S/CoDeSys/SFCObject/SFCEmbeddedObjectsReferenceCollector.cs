using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{8C271C8F-822D-4C2F-846B-AED380B57AC9}")]
internal class SFCEmbeddedObjectsReferenceCollector : IEmbeddedObjectsReferenceCollector, ISFCElementVisitor
{
	private int _nProjectHandle = -1;

	private Guid _guidObjectOwner = Guid.Empty;

	private ObjectsCollectorModes _mode;

	private bool _bEmbeddedOnly;

	private IList<ISFCObjectReference> _objReferences = new LList<ISFCObjectReference>();

	public IList<ISFCObjectReference> References => _objReferences;

	public void Initialize(int nProjectHandle, Guid guidOwnerObject, ObjectsCollectorModes collectorMode, bool bEmbeddedOnly)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		_nProjectHandle = nProjectHandle;
		_guidObjectOwner = guidOwnerObject;
		_mode = collectorMode;
		_bEmbeddedOnly = bEmbeddedOnly;
		_objReferences = new LList<ISFCObjectReference>();
	}

	private string GetAction(ISFCAttribute attributeAction)
	{
		string identifier = Common.GetIdentifier(attributeAction);
		if (!string.IsNullOrWhiteSpace(identifier))
		{
			return identifier;
		}
		return null;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		if ((_mode & 0x10) == 0)
		{
			return;
		}
		string text = ((ISFCElement)sfctrans).Name.Value.Value.Trim();
		if (text.Length > 0)
		{
			ISFCObjectReference val = (ISFCObjectReference)(object)new SFCObjectReference();
			val.Name = text;
			val.Step = null;
			val.Transition = sfctrans;
			val.RefType = (SFCReferencedObjectType)4;
			val.Attribute = ((ISFCElement)sfctrans).Name;
			val.OwnerObjectGuid = _guidObjectOwner;
			IMetaObjectStub transitionSubObject = Common.GetTransitionSubObject(_nProjectHandle, _guidObjectOwner, ((ISFCElement)sfctrans).Name);
			if (transitionSubObject != null)
			{
				val.ObjectGuid = transitionSubObject.ObjectGuid;
				val.Embedded = Common.IsTransitionObjectEmbedded(transitionSubObject);
			}
			if (!_bEmbeddedOnly || val.Embedded)
			{
				_objReferences.Add(val);
			}
		}
	}

	private void Process(ISFCStep sfcStep, ISFCAttribute sfcActionAttribute, SFCReferencedObjectType refType)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		string action = GetAction(sfcActionAttribute);
		if (action != null)
		{
			ISFCObjectReference val = (ISFCObjectReference)(object)new SFCObjectReference();
			val.Name = action;
			val.Step = sfcStep;
			val.Transition = null;
			val.RefType = refType;
			val.Attribute = sfcActionAttribute;
			val.OwnerObjectGuid = _guidObjectOwner;
			IMetaObjectStub actionSubObject = Common.GetActionSubObject(_nProjectHandle, _guidObjectOwner, sfcActionAttribute);
			if (actionSubObject != null)
			{
				val.ObjectGuid = actionSubObject.ObjectGuid;
				val.Embedded = Common.IsActionObjectEmbedded(actionSubObject);
			}
			if (!_bEmbeddedOnly || val.Embedded)
			{
				_objReferences.Add(val);
			}
		}
	}

	public void VisitStep(ISFCStep sfcStep)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		if ((_mode & 1) != 0)
		{
			Process(sfcStep, sfcStep.MainAction, (SFCReferencedObjectType)0);
		}
		if ((_mode & 2) != 0)
		{
			Process(sfcStep, sfcStep.EntryAction, (SFCReferencedObjectType)1);
		}
		if ((_mode & 4) != 0)
		{
			Process(sfcStep, sfcStep.ExitAction, (SFCReferencedObjectType)2);
		}
		if ((_mode & 8) != 0)
		{
			for (int i = 0; i < sfcStep.ActionCount; i++)
			{
				ISFCActionAssociation actionAssociation = sfcStep.GetActionAssociation(i);
				Process(sfcStep, ((ISFCElement)actionAssociation).Name, (SFCReferencedObjectType)3);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}
}
