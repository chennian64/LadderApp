using System;

namespace _3S.CoDeSys.SFCEditor;

public class MyCheckBoxTreeTableViewCellData : IComparable
{
	private bool _bChecked;

	private bool _bHidden;

	private bool _bCategory;

	public bool Checked => _bChecked;

	public bool Hidden => _bHidden;

	public bool IsCategory => _bCategory;

	public MyCheckBoxTreeTableViewCellData(bool bChecked, bool bHidden, bool bCategory)
	{
		_bChecked = bChecked;
		_bHidden = bHidden;
		_bCategory = bCategory;
	}

	public int CompareTo(object obj)
	{
		object obj2 = _bChecked;
		object obj3 = ((MyCheckBoxTreeTableViewCellData)obj)._bChecked;
		if (obj2 is IComparable && obj3 is IComparable)
		{
			return ((IComparable)obj2).CompareTo(obj3);
		}
		return obj2.ToString().CompareTo(obj3.ToString());
	}
}
