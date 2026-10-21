using System.Collections;
using System.Collections.Generic;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

internal sealed class AlarmSortingRestorer : IComparer
{
	private Dictionary<AlarmTreeTableNode, int> _mapNodesToSortFlag;

	internal AlarmSortingRestorer(AlarmTreeTableNode[] nodes)
	{
		_mapNodesToSortFlag = new Dictionary<AlarmTreeTableNode, int>();
		if (nodes != null)
		{
			for (int i = 0; i < nodes.Length; i++)
			{
				_mapNodesToSortFlag.Add(nodes[i], i);
			}
		}
	}

	public int Compare(object x, object y)
	{
		AlarmTreeTableNode key = (AlarmTreeTableNode)x;
		AlarmTreeTableNode key2 = (AlarmTreeTableNode)y;
		int num = 0;
		int value = 0;
		int value2 = 0;
		if (!_mapNodesToSortFlag.TryGetValue(key, out value))
		{
			value = int.MaxValue;
		}
		if (!_mapNodesToSortFlag.TryGetValue(key2, out value2))
		{
			value2 = int.MaxValue;
		}
		if (value < value2)
		{
			return -1;
		}
		if (value > value2)
		{
			return 1;
		}
		return 0;
	}
}
