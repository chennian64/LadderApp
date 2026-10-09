using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class QueryTextToDropEventArgs2 : QueryTextToDropEventArgs
{
	public IDataObject DataObject { get; private set; }

	public QueryTextToDropEventArgs2(string textToDrop, int offset, IDataObject dataObject)
		: base(textToDrop, offset)
	{
		DataObject = dataObject;
	}
}
