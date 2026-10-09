using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCJumpToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCJumpToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCJumpToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertJumpSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Jump;
}
