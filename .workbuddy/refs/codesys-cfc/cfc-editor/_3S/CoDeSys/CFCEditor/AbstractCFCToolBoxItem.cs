using System.Drawing;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractCFCToolBoxItem : IToolBoxItem
{
	public IToolBoxCategory Category => (IToolBoxCategory)(object)CFCToolBoxCategory.Singleton;

	public abstract string Name { get; }

	public abstract string Description { get; }

	public abstract Icon SmallIcon { get; }

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => true;

	public abstract bool Draggable { get; }

	internal abstract ItemType ItemType { get; }
}
