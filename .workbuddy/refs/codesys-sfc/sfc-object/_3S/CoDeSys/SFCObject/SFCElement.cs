using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{0784F6CD-8590-4b86-9458-2F3CB8F21231}")]
[StorageVersion("3.3.0.0")]
public abstract class SFCElement : SFCItem, ISFCElement2, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	[DefaultSerialization("Attributes")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LList<ISFCAttribute> _listAttributes = new LList<ISFCAttribute>();

	protected LDictionary<Guid, ISFCAttribute> _attributes = new LDictionary<Guid, ISFCAttribute>();

	private WeakMulticastDelegate _ehAttributeAdded;

	public override ISFCElement Element => (ISFCElement)(object)this;

	public virtual string VariableName => null;

	public ISFCAttribute Name => GetAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_NAME);

	public ISFCAttribute Comment => GetAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_COMMENT);

	public ISFCAttribute Exclude => GetAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_EXCLUDE);

	public ISFCAttribute Symbol => GetAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_SYMBOL);

	public override long Id
	{
		get
		{
			return base.Id;
		}
		set
		{
			base.Id = value;
			foreach (SFCAttribute listAttribute in _listAttributes)
			{
				listAttribute.IdParent = Id;
			}
		}
	}

	public ISFCAttribute[] Attributes => _listAttributes.ToArray();

	public event SFCAttributeEventHandler AttributeAdded
	{
		add
		{
			_ehAttributeAdded = WeakMulticastDelegate.CombineUnique(_ehAttributeAdded, (Delegate)(object)value);
		}
		remove
		{
			_ehAttributeAdded = WeakMulticastDelegate.Remove(_ehAttributeAdded, (Delegate)(object)value);
		}
	}

	public virtual string GetVariableType(string stNamespace)
	{
		return null;
	}

	public abstract void Accept(ISFCElementVisitor sfcvisitor);

	public ISFCAttribute GetAttribute(Guid guidAttribute)
	{
		if (_attributes.TryGetValue(guidAttribute, out var value))
		{
			return value;
		}
		return null;
	}

	public IInputAssistantCategory[] GetInputAssistantCategories(ISFCItem item)
	{
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		if (item.InputAssistantCategories != null)
		{
			return item.InputAssistantCategories;
		}
		if (item is ISFCAttribute)
		{
			return GetInputAssistantCategories(((ISFCAttribute)item).AttributeId);
		}
		return null;
	}

	public virtual IInputAssistantCategory[] GetInputAssistantCategories(Guid guidAttribute)
	{
		if (guidAttribute == SFCAttributeFactory.GUID_ATTRIBUTE_NAME)
		{
			return InputAssistantCategories;
		}
		return null;
	}

	public override void AfterClone()
	{
		((GenericObject)this).AfterClone();
		foreach (ISFCAttribute listAttribute in _listAttributes)
		{
			_attributes[listAttribute.AttributeId] = listAttribute;
		}
	}

	public override void AfterDeserialize()
	{
		((GenericObject)this).AfterDeserialize();
		foreach (ISFCAttribute listAttribute in _listAttributes)
		{
			_attributes[listAttribute.AttributeId] = listAttribute;
		}
		SFCElementFactory.AddAttribuesTo(this);
	}

	internal void AddAttributes(ISFCAttribute[] attributes)
	{
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Expected O, but got Unknown
		if (attributes == null)
		{
			return;
		}
		for (int i = 0; i < attributes.Length; i++)
		{
			SFCAttribute sFCAttribute = (SFCAttribute)(object)attributes[i];
			if (Id != base.IDVOID)
			{
				sFCAttribute.IdParent = Id;
			}
			if (!_attributes.TryGetValue(sFCAttribute.AttributeId, out var value))
			{
				_listAttributes.Add((ISFCAttribute)(object)sFCAttribute);
				_attributes[sFCAttribute.AttributeId] = (ISFCAttribute)(object)sFCAttribute;
				OnAttributeAdded(new SFCAttributeEventArgs((ISFCElement)(object)this, (ISFCAttribute)(object)sFCAttribute));
				continue;
			}
			int index = _listAttributes.IndexOf(value);
			sFCAttribute.Value.Value = value.Value.Value;
			sFCAttribute.Id = ((ISFCItem)value).Id;
			sFCAttribute.IdParent = ((ISFCItem)value).IdParent;
			_listAttributes[index] = (ISFCAttribute)(object)sFCAttribute;
			_attributes[sFCAttribute.AttributeId] = (ISFCAttribute)(object)sFCAttribute;
		}
	}

	protected ISFCAttribute GetMandatoryAttribute(Guid attribute)
	{
		return GetAttribute(attribute) ?? throw new InvalidOperationException($"Mandatory attribute {attribute.ToString()} not defined!");
	}

	protected void OnAttributeAdded(SFCAttributeEventArgs e)
	{
		if (_ehAttributeAdded != null)
		{
			_ehAttributeAdded.Invoke(this, e);
		}
	}
}
