using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCReturnToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCReturnToolBoxItem_Description;

	public override string Name => Strings.CFCReturnToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.ReturnSmall.ico");

	internal override ItemType ItemType => (ItemType)8;
}
