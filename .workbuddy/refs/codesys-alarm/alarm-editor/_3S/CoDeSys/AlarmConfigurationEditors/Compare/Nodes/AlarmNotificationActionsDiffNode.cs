using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmNotificationActionsDiffNode : TitledDiffNode, IDiffGenericListNode, IDiffGenericNode
{
	internal AlarmNotificationActionsDiffNode()
		: base(Strings.CompareAlarmClassNotificationActions_Text, null)
	{
	}

	public override void InsertAndDeleteFromList(IObject obj, IEnumerable<IDiffGenericListMemberNode> insertions, IEnumerable<IDiffGenericListMemberNode> deletions)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		IAlarmClassObject val = (IAlarmClassObject)obj;
		List<AlarmNotificationActionDiffNode> list = new List<AlarmNotificationActionDiffNode>();
		bool flag = false;
		bool flag2 = false;
		bool bSortAscending = false;
		IEnumerator enumerator = insertions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			flag = true;
			bSortAscending = true;
			list.Add((AlarmNotificationActionDiffNode)enumerator.Current);
		}
		enumerator = deletions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			flag2 = true;
			list.Add((AlarmNotificationActionDiffNode)enumerator.Current);
		}
		if (!(flag || flag2))
		{
			return;
		}
		list.Sort((IComparer<AlarmNotificationActionDiffNode>)(object)new ListMemberNodeComparer(bSortAscending));
		if (flag)
		{
			foreach (AlarmNotificationActionDiffNode item in list)
			{
				val.AddNotificationAction(item.AlarmNotificationAction);
			}
		}
		if (!flag2)
		{
			return;
		}
		foreach (AlarmNotificationActionDiffNode item2 in list)
		{
			val.RemoveNotificationActionAt(item2.VirtualIndex);
		}
	}
}
