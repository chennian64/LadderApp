using System.Collections;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class FixedChoiceTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private LList<object> _items;

	public FixedChoiceTreeTableViewRenderer(ICollection items)
		: base(bPathEllipses: false)
	{
		_items = new LList<object>();
		_items.Capacity = items.Count;
		foreach (object item in items)
		{
			_items.Add(item);
		}
	}

	protected override string ConvertToString(object value)
	{
		if (value is int && (int)value >= 0 && (int)value < _items.Count)
		{
			return base.ConvertToString(_items[(int)value]);
		}
		return null;
	}
}
