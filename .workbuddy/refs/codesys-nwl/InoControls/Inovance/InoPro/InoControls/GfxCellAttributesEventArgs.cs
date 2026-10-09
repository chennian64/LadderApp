using System;

namespace Inovance.InoPro.InoControls;

public class GfxCellAttributesEventArgs : EventArgs
{
	private object _attribute;

	private GfxCellAttributes _attrs;

	private object _newValue;

	private object _oldValue;

	public object Attribute => _attribute;

	public GfxCellAttributes Attrs => _attrs;

	public object NewValue => _newValue;

	public object OldValue => _oldValue;

	public GfxCellAttributesEventArgs(GfxCellAttributes attrs, object attribute, object oldValue, object newValue)
	{
		_attrs = attrs;
		_attribute = attribute;
		_oldValue = oldValue;
		_newValue = newValue;
	}
}
