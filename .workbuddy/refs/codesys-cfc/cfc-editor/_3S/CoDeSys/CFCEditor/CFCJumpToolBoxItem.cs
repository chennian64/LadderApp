using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCJumpToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCJumpToolBoxItem_Description;

	public override string Name => Strings.CFCJumpToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.JumpSmall.ico");

	internal override ItemType ItemType => (ItemType)6;
}
