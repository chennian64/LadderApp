using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmsDiffNode : TitledDiffNode, IDiffGenericListNode, IDiffGenericNode
{
	internal AlarmsDiffNode()
		: base(Strings.CompareAlarms_Text, Utils.GetIcon("AlarmGroupSmall"))
	{
	}

	public override void InsertAndDeleteFromList(IObject obj, IEnumerable<IDiffGenericListMemberNode> insertions, IEnumerable<IDiffGenericListMemberNode> deletions)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		IAlarmGroupObject val = (IAlarmGroupObject)obj;
		List<AlarmDiffNode> list = new List<AlarmDiffNode>();
		bool flag = false;
		bool flag2 = false;
		bool bSortAscending = false;
		IEnumerator enumerator = insertions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			flag = true;
			bSortAscending = true;
			list.Add((AlarmDiffNode)enumerator.Current);
		}
		enumerator = deletions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			flag2 = true;
			list.Add((AlarmDiffNode)enumerator.Current);
		}
		if (!(flag || flag2))
		{
			return;
		}
		list.Sort((IComparer<AlarmDiffNode>)(object)new ListMemberNodeComparer(bSortAscending));
		if (flag)
		{
			foreach (AlarmDiffNode item in list)
			{
				val.AddAlarm(item.Alarm);
			}
		}
		if (!flag2)
		{
			return;
		}
		foreach (AlarmDiffNode item2 in list)
		{
			val.RemoveAlarm(item2.Alarm);
		}
	}
}
