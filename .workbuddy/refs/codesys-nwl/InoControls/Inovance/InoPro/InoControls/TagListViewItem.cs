namespace Inovance.InoPro.InoControls;

public class TagListViewItem
{
	private TagListViewItemState _eState;

	private object _tag;

	private string _text;

	public TagListViewItemState State
	{
		get
		{
			return _eState;
		}
		set
		{
			_eState = value;
		}
	}

	public object Tag => _tag;

	public string Text => _text;

	public TagListViewItem(object tag, string text)
	{
		_tag = tag;
		_text = text;
	}
}
