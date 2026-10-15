using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPointerToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCPointerToolBoxItem_Description;

	public override string Name => Strings.CFCPointerToolBoxItem_Name;

	public override bool Draggable => false;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PointerSmall.ico");

	internal override ItemType ItemType => (ItemType)1;
}
