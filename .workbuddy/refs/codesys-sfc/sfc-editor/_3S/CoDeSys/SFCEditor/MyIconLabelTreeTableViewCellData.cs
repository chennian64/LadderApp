using System;
using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

public class MyIconLabelTreeTableViewCellData : IComparable
{
	private Image _image;

	private object _label;

	private bool _bCategory;

	public Image Image => _image;

	public object Label => _label;

	public bool IsCategory => _bCategory;

	public MyIconLabelTreeTableViewCellData(Image image, object label, bool bCategory)
	{
		_image = image;
		_label = label;
		_bCategory = bCategory;
	}

	public int CompareTo(object obj)
	{
		object label = _label;
		object label2 = ((MyIconLabelTreeTableViewCellData)obj)._label;
		if (label is IComparable && label2 is IComparable)
		{
			return ((IComparable)label).CompareTo(label2);
		}
		return label.ToString().CompareTo(label2.ToString());
	}
}
