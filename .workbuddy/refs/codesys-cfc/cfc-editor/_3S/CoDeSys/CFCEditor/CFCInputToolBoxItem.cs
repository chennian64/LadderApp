using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCInputToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCInputToolBoxItem_Description;

	public override string Name => Strings.CFCInputToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.InputSmall.ico");

	internal override ItemType ItemType => (ItemType)3;
}
