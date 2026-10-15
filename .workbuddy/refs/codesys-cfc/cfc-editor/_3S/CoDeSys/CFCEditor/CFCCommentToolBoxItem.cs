using System.Drawing;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCCommentToolBoxItem : AbstractCFCToolBoxItem
{
	public override string Description => Strings.CFCCommentToolBoxItem_Description;

	public override string Name => Strings.CFCCommentToolBoxItem_Name;

	public override bool Draggable => true;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CommentSmall.ico");

	internal override ItemType ItemType => (ItemType)11;
}
