using System;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class SelectedItemChangeEventArgs : EventArgs
{
	private ZoomableImageListViewItem _item;

	public ZoomableImageListViewItem Item => _item;

	public SelectedItemChangeEventArgs(ZoomableImageListViewItem item)
	{
		_item = item;
	}
}
