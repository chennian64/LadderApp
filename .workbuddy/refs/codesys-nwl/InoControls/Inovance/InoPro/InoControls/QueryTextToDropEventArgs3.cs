using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class QueryTextToDropEventArgs3 : QueryTextToDropEventArgs2
{
	public int SelectionStart { get; set; }

	public int SelectionLength { get; set; }

	public QueryTextToDropEventArgs3(string textToDrop, int offset, IDataObject dataObject)
		: base(textToDrop, offset, dataObject)
	{
		SelectionStart = -1;
		SelectionLength = 0;
	}
}
