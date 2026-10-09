using System.Collections;
using System.Collections.Specialized;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class FixedChoiceTableCellRenderer : StringBaseTableCellRenderer
{
	private StringCollection _itemList;

	public FixedChoiceTableCellRenderer(ICollection itemList, HorizontalAlignment alignment)
		: base(alignment)
	{
		_itemList = new StringCollection();
		foreach (string item in itemList)
		{
			_itemList.Add(item);
		}
	}

	protected override string ConvertValue(object value)
	{
		return _itemList[(int)value];
	}
}
