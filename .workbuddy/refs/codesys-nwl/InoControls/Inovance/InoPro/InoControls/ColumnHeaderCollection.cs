using System;
using System.Collections;
using System.Collections.Generic;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColumnHeaderCollection : IEnumerable<ColumnHeader>, IEnumerable
{
	private TreeTableView _treeTableView;

	public int Count => _treeTableView.ColumnsSortedByViewIndex.Count;

	public ColumnHeader this[int modelIndex]
	{
		get
		{
			int viewColumnIndex = _treeTableView.GetViewColumnIndex(modelIndex);
			return _treeTableView.ColumnsSortedByViewIndex[viewColumnIndex];
		}
	}

	internal ColumnHeaderCollection(TreeTableView treeTableView)
	{
		if (treeTableView == null)
		{
			throw new ArgumentNullException("treeTableView");
		}
		_treeTableView = treeTableView;
	}

	public IEnumerator<ColumnHeader> GetEnumerator()
	{
		for (int i = 0; i < Count; i++)
		{
			yield return this[i];
		}
	}

	IEnumerator IEnumerable.GetEnumerator()
	{
		for (int i = 0; i < Count; i++)
		{
			yield return this[i];
		}
	}
}
