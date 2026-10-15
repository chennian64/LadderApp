using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSourceConnectionMarkToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Name => Strings.CFCSourceConnectionMarkToolBoxItem_Name;

	public override string Description => Strings.CFCSourceConnectionMarkToolBoxItem_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SourceConnectionMarkSmall.ico");

	public override bool Draggable => true;

	internal override ItemType ItemType => (ItemType)14;
}
