using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCOutputToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCOutputToolBoxItem_Description;

	public override string Name => Strings.CFCOutputToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OutputSmall.ico");

	internal override ItemType ItemType => (ItemType)4;
}
