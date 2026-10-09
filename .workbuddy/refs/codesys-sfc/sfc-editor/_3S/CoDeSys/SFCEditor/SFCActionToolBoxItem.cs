using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCActionToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCActionToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCActionToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertActionSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Action;
}
