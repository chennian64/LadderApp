using System;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public sealed class GfxCellAttributes : ICloneable
{
	private LDictionary<object, object> _attrs;

	private WeakMulticastDelegate _ehChanged;

	public object this[object attribute] => this[attribute, null];

	public object this[object attribute, object defaultValue]
	{
		get
		{
			if (_attrs.ContainsKey(attribute))
			{
				return _attrs[attribute];
			}
			return defaultValue;
		}
	}

	public event GfxCellAttributesEventHandler Changed
	{
		add
		{
			_ehChanged = WeakMulticastDelegate.CombineUnique(_ehChanged, value);
		}
		remove
		{
			_ehChanged = WeakMulticastDelegate.Remove(_ehChanged, value);
		}
	}

	public GfxCellAttributes()
	{
		_attrs = new LDictionary<object, object>();
	}

	public object Clone()
	{
		GfxCellAttributes gfxCellAttributes = new GfxCellAttributes();
		foreach (KeyValuePair<object, object> attr in _attrs)
		{
			if (attr.Value is ICloneable)
			{
				gfxCellAttributes.Define(attr.Key, ((ICloneable)attr.Value).Clone());
			}
			else
			{
				gfxCellAttributes.Define(attr.Key, attr.Value);
			}
		}
		return gfxCellAttributes;
	}

	public void Define(object attribute, object value)
	{
		object obj = this[attribute];
		_attrs[attribute] = value;
		object obj2 = this[attribute];
		if (obj != obj2)
		{
			RaiseChanged(new GfxCellAttributesEventArgs(this, attribute, obj, obj2));
		}
	}

	private void OnBaseAttrsChanged(object sender, GfxCellAttributesEventArgs e)
	{
		RaiseChanged(e);
	}

	private void RaiseChanged(GfxCellAttributesEventArgs e)
	{
		if (_ehChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehChanged.Invoke(args);
		}
	}

	public void Reset(object attribute)
	{
		object obj = this[attribute];
		_attrs.Remove(attribute);
		object obj2 = this[attribute];
		if (obj != obj2)
		{
			RaiseChanged(new GfxCellAttributesEventArgs(this, attribute, obj, obj2));
		}
	}
}
