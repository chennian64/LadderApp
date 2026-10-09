using System;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{21F3F16E-04FA-4637-B6B7-D84E4192E99F}")]
[StorageVersion("3.3.0.0")]
public class SFCAttribute : SFCItem, ISFCAttribute, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	protected bool _bReadOnlyInst;

	[DefaultSerialization("AttributeId")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected Guid _attributeId;

	[DefaultSerialization("Value")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected IGenericValue _value;

	private WeakMulticastDelegate _ehValueChanged;

	public Guid AttributeId
	{
		get
		{
			return _attributeId;
		}
		set
		{
			CheckReadOnly();
			_attributeId = value;
			_bReadOnlyInst = true;
		}
	}

	public IGenericValue Value
	{
		get
		{
			return _value;
		}
		set
		{
			//IL_001e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0028: Expected O, but got Unknown
			//IL_0044: Unknown result type (might be due to invalid IL or missing references)
			//IL_004e: Expected O, but got Unknown
			if (_value != value)
			{
				if (_value != null)
				{
					_value.ValueChanged -= new GenericValueChangedEventHandler(HandleValueChanged);
				}
				_value = value;
				if (_value != null)
				{
					_value.ValueChanged += new GenericValueChangedEventHandler(HandleValueChanged);
				}
			}
		}
	}

	public override IInputAssistantCategory[] InputAssistantCategories => null;

	public event SFCAttributeValueChangedEventHandler ValueChanged
	{
		add
		{
			_ehValueChanged = WeakMulticastDelegate.CombineUnique(_ehValueChanged, (Delegate)(object)value);
		}
		remove
		{
			_ehValueChanged = WeakMulticastDelegate.Remove(_ehValueChanged, (Delegate)(object)value);
		}
	}

	protected void CheckReadOnly()
	{
		if (_bReadOnlyInst)
		{
			throw new InvalidOperationException("Object is read only!");
		}
	}

	public override void AfterClone()
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Expected O, but got Unknown
		((GenericObject)this).AfterClone();
		_bReadOnlyInst = true;
		_value.ValueChanged += new GenericValueChangedEventHandler(HandleValueChanged);
	}

	public override void AfterDeserialize()
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Expected O, but got Unknown
		((GenericObject)this).AfterDeserialize();
		_bReadOnlyInst = true;
		_value.ValueChanged += new GenericValueChangedEventHandler(HandleValueChanged);
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		if (nLength == 0)
		{
			if (bWord)
			{
				int num = TextUtilities.FindWordStart(Value.Value, nOffset, null);
				int num2 = TextUtilities.FindWordEnd(Value.Value, nOffset, null);
				nOffset = (short)num;
				nLength = num2 - num;
				return Value.Value.Substring(nOffset, nLength);
			}
			nOffset = 0;
			nLength = Value.Value.Length;
			return Value.Value;
		}
		return Value.Value.Substring(nOffset, nLength);
	}

	protected virtual void OnValueChanged(SFCAttributeValueChangedEventArgs e)
	{
		if (_ehValueChanged != null)
		{
			_ehValueChanged.Invoke(this, e);
		}
	}

	protected void HandleValueChanged(object sender, GenericValueChangedEventArgs e)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		OnValueChanged(new SFCAttributeValueChangedEventArgs((ISFCAttribute)(object)this, e.OldValue));
	}
}
