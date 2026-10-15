using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.CFCEditor;

internal class ListViewInsertionMark
{
	private ListView _listView;

	private bool _appearsAfterItem;

	private int _index;

	private bool _nearestIndexWorks;

	internal bool AppearsAfterItem
	{
		get
		{
			return _appearsAfterItem;
		}
		set
		{
			_appearsAfterItem = value;
			_listView.InsertionMark.AppearsAfterItem = value;
		}
	}

	internal int Index
	{
		get
		{
			return _index;
		}
		set
		{
			_index = value;
			_listView.InsertionMark.Index = value;
		}
	}

	internal ListViewInsertionMark(ListView listView)
	{
		if (listView == null)
		{
			throw new ArgumentNullException("listView");
		}
		_listView = listView;
	}

	internal int NearestIndex(Point pt)
	{
		int num = _listView.InsertionMark.NearestIndex(pt);
		if (num >= 0)
		{
			_nearestIndexWorks = true;
			return num;
		}
		if (_nearestIndexWorks)
		{
			return -1;
		}
		return _listView.GetItemAt(pt.X, pt.Y)?.Index ?? (_listView.Items.Count - 1);
	}
}
