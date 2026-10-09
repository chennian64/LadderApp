using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCStepToolBoxItem : AbstractSFCToolBoxItem
{
	public override string Name => Strings.GetString("SFCStepToolBoxItem_Name");

	public override string Description => Strings.GetString("SFCStepToolBoxItem_Description");

	public override Icon SmallIcon => Strings.GetIcon("InsertStepSmall.ico");

	public override bool Draggable => true;

	internal override KindOfToolBoxItem KindOf => KindOfToolBoxItem.Step;
}
