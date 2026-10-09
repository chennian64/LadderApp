using System;
using System.Collections;

namespace Inovance.InoPro.InoControls;

public class PropertyModelEventArgs : EventArgs
{
	private IPropertyNode[] _changedNodes;

	private ArrayList _values;

	public IPropertyNode[] PropertyNodes => _changedNodes;

	public ArrayList Values => _values;

	public PropertyModelEventArgs(IPropertyNode[] changedNodes, ArrayList values)
	{
		_changedNodes = changedNodes;
		_values = values;
	}
}
