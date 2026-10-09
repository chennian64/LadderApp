using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class IconListboxItem
{
	private Icon _icon;

	private object _tag;

	public Icon Icon => _icon;

	public object Tag => _tag;

	public virtual string TextToDisplay
	{
		get
		{
			if (_tag == null)
			{
				return "(null)";
			}
			return _tag.ToString();
		}
	}

	public IconListboxItem(object tag, Icon icon)
	{
		_tag = tag;
		_icon = icon;
	}
}
