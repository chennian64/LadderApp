using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCControlpointPointerToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCControlpointPointerToolBoxItem_Description;

	public override string Name => Strings.CFCControlpointPointerToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PointerControlpoint.ico");

	internal override ItemType ItemType => (ItemType)16;
}
