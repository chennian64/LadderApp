using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCComposerToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCComposerToolBoxItem_Description;

	public override string Name => Strings.CFCComposerToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.ComposerSmall.ico");

	internal override ItemType ItemType => (ItemType)9;
}
