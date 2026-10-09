using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{4ECB29E8-A90A-4646-84AC-2FF54215AB29}")]
[StorageVersion("3.3.0.0")]
public class SFCTransition : SFCElement, ISFCTransition2, ISFCTransition, ISFCSegmentElement, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	[DefaultSerialization("VariableName")]
	[StorageVersion("3.4.0.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stVariableName;

	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ISFCTransition _sfcTransSpare;

	[DefaultSerialization("EmbeddedTransition")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IObject _objEmbeddedTransition;

	[DefaultSerialization("EmbeddedTransitionProperties")]
	[StorageVersion("3.5.9.0")]
	[StorageDefaultValueEmptyCollection]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<IObjectProperty> _embeddedTransitionProperties = new LList<IObjectProperty>();

	public override string VariableName
	{
		get
		{
			if (_sfcTransSpare != null)
			{
				return ((ISFCElement)_sfcTransSpare).VariableName;
			}
			return _stVariableName;
		}
	}

	public override IInputAssistantCategory[] InputAssistantCategories => SFCItem.INPUT_ASSISTANT_CATEGORIES_TRANS;

	public IObject EmbeddedTransition
	{
		get
		{
			return _objEmbeddedTransition;
		}
		set
		{
			_objEmbeddedTransition = value;
		}
	}

	public IList<IObjectProperty> EmbeddedTransitionProperties => _embeddedTransitionProperties;

	internal void SetSpareTransition(ISFCTransition sfcTransSpare)
	{
		_sfcTransSpare = sfcTransSpare;
	}

	internal void SetVariableName(string st)
	{
		_stVariableName = st;
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitTransition((ISFCTransition)(object)this);
	}

	public override string GetVariableType(string stNamespace)
	{
		return "BOOL";
	}
}
