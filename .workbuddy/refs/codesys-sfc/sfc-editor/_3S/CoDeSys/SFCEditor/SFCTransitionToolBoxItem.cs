using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCTransitionToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCTransitionToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCTransitionToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertTransSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Transition;
}
