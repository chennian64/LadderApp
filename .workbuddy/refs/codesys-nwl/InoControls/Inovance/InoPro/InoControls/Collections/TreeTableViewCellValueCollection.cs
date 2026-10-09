using System;
using System.Collections;

namespace Inovance.InoPro.InoControls.Collections;

public class TreeTableViewCellValueCollection : CollectionBase
{
	private bool _placeholder;

	public object this[int nModelColumnIndex]
	{
		get
		{
			return base.List[nModelColumnIndex];
		}
		set
		{
			base.List[nModelColumnIndex] = value;
		}
	}

	public bool Placeholder
	{
		get
		{
			return _placeholder;
		}
		set
		{
			if (value != _placeholder)
			{
				_placeholder = value;
				OnChanged();
			}
		}
	}

	public event EventHandler Changed;

	public int Add(object value)
	{
		return base.List.Add(value);
	}

	protected virtual void OnChanged()
	{
		if (this.Changed != null)
		{
			this.Changed(this, EventArgs.Empty);
		}
	}

	protected override void OnClearComplete()
	{
		OnChanged();
	}

	protected override void OnInsertComplete(int nIndex, object value)
	{
		OnChanged();
	}

	protected override void OnRemoveComplete(int nIndex, object value)
	{
		OnChanged();
	}

	protected override void OnSetComplete(int nIndex, object oldValue, object newValue)
	{
		OnChanged();
	}
}
