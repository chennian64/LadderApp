using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCBranchToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCBranchToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCBranchToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertDivergenceSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Branch;
}
