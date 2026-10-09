using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class IconLabelTreeTableViewCellData : IComparable
{
	private Image _image;

	private object _label;

	public Image Image => _image;

	public object Label => _label;

	public IconLabelTreeTableViewCellData(Image image, object label)
	{
		_image = image;
		_label = label;
	}

	public int CompareTo(object obj)
	{
		object label = _label;
		object label2 = ((IconLabelTreeTableViewCellData)obj)._label;
		if (label is IComparable && label2 is IComparable)
		{
			return ((IComparable)label).CompareTo(label2);
		}
		return label.ToString().CompareTo(label2.ToString());
	}
}
