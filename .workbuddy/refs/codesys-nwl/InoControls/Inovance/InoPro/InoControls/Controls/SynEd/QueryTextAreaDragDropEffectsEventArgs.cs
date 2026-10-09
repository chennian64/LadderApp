using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.Controls.SynEd;

public class QueryTextAreaDragDropEffectsEventArgs
{
	public IDataObject DataObject { get; private set; }

	public DragDropEffects DragDropEffect { get; set; }

	public QueryTextAreaDragDropEffectsEventArgs(IDataObject data)
	{
		DataObject = data;
		DragDropEffect = DragDropEffects.None;
	}
}
