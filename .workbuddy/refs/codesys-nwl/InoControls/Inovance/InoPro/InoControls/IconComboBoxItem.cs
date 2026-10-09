using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class IconComboBoxItem
{
	private Icon _icon;

	private string _stText;

	private object _tag;

	public Icon Icon
	{
		get
		{
			return _icon;
		}
		set
		{
			_icon = value;
		}
	}

	public object Tag
	{
		get
		{
			return _tag;
		}
		set
		{
			_tag = value;
		}
	}

	public string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			_stText = value;
		}
	}

	public IconComboBoxItem()
		: this(string.Empty)
	{
	}

	public IconComboBoxItem(string stText)
		: this(stText, null, null)
	{
	}

	public IconComboBoxItem(string stText, Icon icon, object tag)
	{
		_stText = stText;
		_icon = icon;
		_tag = tag;
	}

	public override string ToString()
	{
		return _stText;
	}
}
