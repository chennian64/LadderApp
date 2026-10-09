using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class StringTableCellRenderer : StringBaseTableCellRenderer
{
	public StringTableCellRenderer(HorizontalAlignment alignment)
		: base(alignment)
	{
	}

	protected override string ConvertValue(object value)
	{
		return (string)value;
	}
}
