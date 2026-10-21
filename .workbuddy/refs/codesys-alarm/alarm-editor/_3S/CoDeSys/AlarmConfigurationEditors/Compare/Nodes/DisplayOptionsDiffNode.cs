using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class DisplayOptionsDiffNode : TitledDiffNode, IDiffGenericListNode, IDiffGenericNode
{
	internal DisplayOptionsDiffNode()
		: base(Strings.CompareDisplayOptions_Text, null)
	{
	}

	public override void InsertAndDeleteFromList(IObject obj, IEnumerable<IDiffGenericListMemberNode> insertions, IEnumerable<IDiffGenericListMemberNode> deletions)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		IAlarmClassObject val = (IAlarmClassObject)obj;
		IEnumerator enumerator = insertions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			DisplayOptionDiffNode displayOptionDiffNode = (DisplayOptionDiffNode)enumerator.Current;
			val.SetDisplayOptions(displayOptionDiffNode.AlarmState, displayOptionDiffNode.DisplayOptions);
		}
		enumerator = deletions.GetEnumerator();
		while (enumerator.MoveNext())
		{
			DisplayOptionDiffNode displayOptionDiffNode2 = (DisplayOptionDiffNode)enumerator.Current;
			val.RemoveDisplayOptions(displayOptionDiffNode2.AlarmState);
		}
	}
}
