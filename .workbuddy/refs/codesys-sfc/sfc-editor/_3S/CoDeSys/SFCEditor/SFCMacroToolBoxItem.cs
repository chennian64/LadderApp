using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCMacroToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCMacroToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCMacroToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertMacroSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Macro;
}
