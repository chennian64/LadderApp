using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class BeginDragDropEventArgs : EventArgs
{
	public IDataObject DataObject { get; private set; }

	public BeginDragDropEventArgs(IDataObject dataObject)
	{
		DataObject = dataObject;
	}
}
