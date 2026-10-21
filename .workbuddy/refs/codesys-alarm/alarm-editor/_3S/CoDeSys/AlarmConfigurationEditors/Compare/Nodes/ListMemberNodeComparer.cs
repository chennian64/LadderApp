using System.Collections.Generic;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class ListMemberNodeComparer : IComparer<IDiffGenericListMemberNode>
{
	private bool _bSortAscending;

	internal ListMemberNodeComparer(bool bSortAscending)
	{
		_bSortAscending = bSortAscending;
	}

	public int Compare(IDiffGenericListMemberNode x, IDiffGenericListMemberNode y)
	{
		int num = x.VirtualIndex.CompareTo(y.VirtualIndex);
		if (_bSortAscending)
		{
			return num;
		}
		return -num;
	}
}
