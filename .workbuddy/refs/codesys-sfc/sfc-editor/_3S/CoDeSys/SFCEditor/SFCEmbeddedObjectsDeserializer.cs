#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCEmbeddedObjectsDeserializer : ISFCElementVisitor
{
	private int _nProjectHandle;

	private Guid _guidParentPOU;

	private Guid _guidNamespace;

	private SFCEditor _editor;

	public SFCEmbeddedObjectsDeserializer(int nProjectHandle, Guid guidParentPOU, SFCEditor editor)
	{
		_nProjectHandle = nProjectHandle;
		_guidParentPOU = guidParentPOU;
		IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guidParentPOU);
		_guidNamespace = metaObjectStub.Namespace;
		_editor = editor;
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
		ISFCTransition2 val = (ISFCTransition2)(object)((sfctrans is ISFCTransition2) ? sfctrans : null);
		if (val != null && val.EmbeddedTransition != null)
		{
			string value = ProcessObject(val.EmbeddedTransition, val.EmbeddedTransitionProperties, ((ISFCElement)val).Name);
			((ISFCElement)val).Name.Value.Value = value;
			val.EmbeddedTransition = null;
			val.EmbeddedTransitionProperties.Clear();
		}
	}

	private string GetReferencedObjectName(ISFCAttribute attributeAction)
	{
		string identifier = Common.GetIdentifier(attributeAction);
		if (!string.IsNullOrWhiteSpace(identifier))
		{
			return identifier;
		}
		return null;
	}

	private string ProcessObject(IObject obj, IList<IObjectProperty> objProps, ISFCAttribute sfcAttribute)
	{
		string text = null;
		Guid empty = Guid.Empty;
		string referencedObjectName = GetReferencedObjectName(sfcAttribute);
		Debug.Assert(referencedObjectName != null);
		text = APEnvironment.ObjectMgr.GetUniqueName(_nProjectHandle, _guidParentPOU, _guidNamespace, referencedObjectName, ref empty);
		_editor.PerformAction(new CreateEmbeddedObjectAction(_editor, _nProjectHandle, _guidParentPOU, obj, objProps, text, bSelection: false));
		return text;
	}

	private void ProcessStepAction(IObject obj, IList<IObjectProperty> objProps, ISFCStep2 step, ISFCAttribute sfcActionAttribute)
	{
		if (obj != null)
		{
			string value = ProcessObject(obj, objProps, sfcActionAttribute);
			((ISFCAttributeContainer)step).GetAttribute(sfcActionAttribute.AttributeId).Value.Value = value;
		}
	}

	public void VisitStep(ISFCStep sfcstep1)
	{
		ISFCStep2 val = (ISFCStep2)(object)((sfcstep1 is ISFCStep2) ? sfcstep1 : null);
		if (val != null)
		{
			ProcessStepAction(val.EmbeddedMainAction, val.EmbeddedMainActionProperties, val, ((ISFCStep)val).MainAction);
			val.EmbeddedMainAction = null;
			val.EmbeddedMainActionProperties.Clear();
			ProcessStepAction(val.EmbeddedEntryAction, val.EmbeddedEntryActionProperties, val, ((ISFCStep)val).EntryAction);
			val.EmbeddedEntryAction = null;
			val.EmbeddedEntryActionProperties.Clear();
			ProcessStepAction(val.EmbeddedExitAction, val.EmbeddedExitActionProperties, val, ((ISFCStep)val).ExitAction);
			val.EmbeddedExitAction = null;
			val.EmbeddedExitActionProperties.Clear();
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
