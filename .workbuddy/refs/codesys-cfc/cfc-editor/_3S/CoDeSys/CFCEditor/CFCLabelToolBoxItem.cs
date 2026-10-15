using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCLabelToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCLabelToolBoxItem_Description;

	public override string Name => Strings.CFCLabelToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.LabelSmall.ico");

	internal override ItemType ItemType => (ItemType)7;
}
