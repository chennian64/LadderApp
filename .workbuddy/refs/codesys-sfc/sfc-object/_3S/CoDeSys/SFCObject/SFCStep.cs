using System;
using System.Collections.Generic;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{86EE92A2-D863-4136-BE27-82B36D84211C}")]
[StorageVersion("3.3.0.0")]
public class SFCStep : SFCContainer, ISFCStep2, ISFCStep, ISFCSegmentElement, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer, ISFCContainer
{
	[DefaultSerialization("EmbeddedMainAction")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IObject _objEmbeddedMainAction;

	[DefaultSerialization("EmbeddedEntryAction")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IObject _objEmbeddedEntryAction;

	[DefaultSerialization("EmbeddedExitAction")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IObject _objEmbeddedExitAction;

	[DefaultSerialization("EmbeddedMainActionProperties")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValueEmptyCollection]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<IObjectProperty> _embeddedMainActionProperties = new LList<IObjectProperty>();

	[DefaultSerialization("EmbeddedEntryActionProperties")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValueEmptyCollection]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<IObjectProperty> _embeddedEntryActionProperties = new LList<IObjectProperty>();

	[DefaultSerialization("EmbeddedExitActionProperties")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValueEmptyCollection]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<IObjectProperty> _embeddedExitActionProperties = new LList<IObjectProperty>();

	public ISFCAttribute MinTime => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_MINTIME);

	public ISFCAttribute MaxTime => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_MAXTIME);

	public ISFCAttribute MainAction => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_MAINACTION);

	public ISFCAttribute EntryAction => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_ENTRYACTION);

	public ISFCAttribute ExitAction => GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_EXITACTION);

	public bool InitStep
	{
		get
		{
			IGenericValue value = GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_INITSTEP).Value;
			return ((IBoolValue)(((value is IBoolValue) ? value : null) ?? throw new InvalidOperationException("Attribute InitStep is not of type BOOL"))).TypedValue;
		}
		set
		{
			IGenericValue value2 = GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_INITSTEP).Value;
			((IBoolValue)(((value2 is IBoolValue) ? value2 : null) ?? throw new InvalidOperationException("Attribute InitStep is not of type BOOL"))).TypedValue = value;
		}
	}

	public override string VariableName => Common.GetIdentifier(base.Name);

	public int ActionCount => base.Count;

	public IObject EmbeddedMainAction
	{
		get
		{
			return _objEmbeddedMainAction;
		}
		set
		{
			_objEmbeddedMainAction = value;
		}
	}

	public IObject EmbeddedEntryAction
	{
		get
		{
			return _objEmbeddedEntryAction;
		}
		set
		{
			_objEmbeddedEntryAction = value;
		}
	}

	public IObject EmbeddedExitAction
	{
		get
		{
			return _objEmbeddedExitAction;
		}
		set
		{
			_objEmbeddedExitAction = value;
		}
	}

	public IList<IObjectProperty> EmbeddedMainActionProperties => _embeddedMainActionProperties;

	public IList<IObjectProperty> EmbeddedEntryActionProperties => _embeddedEntryActionProperties;

	public IList<IObjectProperty> EmbeddedExitActionProperties => _embeddedExitActionProperties;

	public override string GetVariableType(string stNamespace)
	{
		if (stNamespace != null && stNamespace.Length > 0)
		{
			return stNamespace + "." + GetVariableType(null);
		}
		return "SFCStepType";
	}

	public ISFCActionAssociation GetActionAssociation(int idx)
	{
		ISFCElement obj = Get(idx);
		return (ISFCActionAssociation)(object)((obj is ISFCActionAssociation) ? obj : null);
	}

	public void InsertActionAssociation(int idx, ISFCActionAssociation aa)
	{
		Insert(idx, (ISFCElement)(object)aa);
	}

	public void AppendActionAssociation(ISFCActionAssociation aa)
	{
		Append((ISFCElement)(object)aa);
	}

	public void RemoveActionAssociation(int idx)
	{
		Remove(idx);
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitStep((ISFCStep)(object)this);
	}

	public override IInputAssistantCategory[] GetInputAssistantCategories(Guid guidAttribute)
	{
		if (guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_ENTRYACTION || guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_EXITACTION || guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_MAINACTION)
		{
			return SFCItem.INPUT_ASSISTANT_CATEGORIES_ACTIONS;
		}
		if (guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_MINTIME || guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_MAXTIME)
		{
			return SFCItem.INPUT_ASSISTANT_CATEGORIES_TIMES;
		}
		return base.GetInputAssistantCategories(guidAttribute);
	}
}
