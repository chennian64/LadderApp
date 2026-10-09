using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class NumericTableCellRenderer : StringBaseTableCellRenderer
{
	private string _stFormat;

	public NumericTableCellRenderer(string stFormat, HorizontalAlignment alignment)
		: base(alignment)
	{
		_stFormat = stFormat;
	}

	protected override string ConvertValue(object value)
	{
		return ((decimal)value).ToString(_stFormat);
	}
}
