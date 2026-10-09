using System.Collections;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class FixedChoiceCellTreeTableViewCellData : GenericCellTreeTableViewCellData
{
	private LList<object> _items = new LList<object>();

	private int _selection;

	public IList Items => _items;

	public int Selection => _selection;

	public override GenericCellDataType Type => GenericCellDataType.FixedChoice;

	public FixedChoiceCellTreeTableViewCellData(int selection, ICollection items)
	{
		_selection = selection;
		_items.Capacity = items.Count;
		foreach (object item in items)
		{
			_items.Add(item);
		}
	}

	public override int CompareTo(object obj)
	{
		return ToString().CompareTo(obj.ToString());
	}

	public override string ToString()
	{
		if (_selection >= 0)
		{
			try
			{
				return _items[_selection].ToString();
			}
			catch
			{
			}
		}
		return string.Empty;
	}
}
