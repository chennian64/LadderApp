using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSelectorToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCSelectorToolBoxItem_Description;

	public override string Name => Strings.CFCSelectorToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SelectorSmall.ico");

	internal override ItemType ItemType => (ItemType)10;
}
