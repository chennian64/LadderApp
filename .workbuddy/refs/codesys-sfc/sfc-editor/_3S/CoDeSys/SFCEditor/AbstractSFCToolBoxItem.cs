using System.Drawing;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class AbstractSFCToolBoxItem : IToolBoxItem
{
	public IToolBoxCategory Category => (IToolBoxCategory)(object)SFCToolBoxCategory.Singleton;

	public abstract string Name { get; }

	public abstract string Description { get; }

	public abstract Icon SmallIcon { get; }

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => true;

	public abstract bool Draggable { get; }

	internal abstract KindOfToolBoxItem KindOf { get; }

	public override bool Equals(object obj)
	{
		if (!(obj is AbstractSFCToolBoxItem abstractSFCToolBoxItem))
		{
			return false;
		}
		return abstractSFCToolBoxItem.Name == Name;
	}

	public override int GetHashCode()
	{
		return Name.GetHashCode();
	}
}
