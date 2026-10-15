using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPageToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Name => Strings.CFCPageToolBoxItem_Name;

	public override string Description => Strings.CFCPageToolBoxItem_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PageSmall.ico");

	public override bool Draggable => true;

	internal override ItemType ItemType => (ItemType)2;
}
