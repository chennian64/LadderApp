using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCOutputPinToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCOutputPinToolBoxItem_Description;

	public override string Name => Strings.CFCOutputPinToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OutputPinSmall.ico");

	internal override ItemType ItemType => (ItemType)13;
}
