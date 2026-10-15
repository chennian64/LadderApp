using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSinkConnectionMarkToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Name => Strings.CFCSinkConnectionMarkToolBoxItem_Name;

	public override string Description => Strings.CFCSinkConnectionMarkToolBoxItem_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.SinkConnectionMarkSmall.ico");

	public override bool Draggable => true;

	internal override ItemType ItemType => (ItemType)15;
}
