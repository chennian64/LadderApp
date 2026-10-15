using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCInputPinToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCInputPinToolBoxItem_Description;

	public override string Name => Strings.CFCInputPinToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.InputPinSmall.ico");

	internal override ItemType ItemType => (ItemType)12;
}
