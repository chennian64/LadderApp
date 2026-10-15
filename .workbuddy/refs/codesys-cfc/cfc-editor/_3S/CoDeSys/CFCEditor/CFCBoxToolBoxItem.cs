using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCBoxToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCBoxToolBoxItem_Description;

	public override string Name => Strings.CFCBoxToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.BoxSmall.ico");

	internal override ItemType ItemType => (ItemType)5;
}
