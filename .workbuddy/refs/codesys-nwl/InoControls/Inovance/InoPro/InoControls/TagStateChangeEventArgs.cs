using System;

namespace Inovance.InoPro.InoControls;

[Serializable]
public class TagStateChangeEventArgs : EventArgs
{
	private TagListViewItem _item;

	public TagListViewItem Item => _item;

	public TagStateChangeEventArgs(TagListViewItem item)
	{
		_item = item;
	}
}
