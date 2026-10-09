using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class PrimaryPinGroup : AbstractPinGroup
{
	public override Rectangle BoundingBoxOverall => BoundingBoxNames;

	public override string Name => string.Empty;

	public override GroupState State => GroupState.Expanded;

	public PrimaryPinGroup(long lIdBox)
	{
		_lIdBox = lIdBox;
	}
}
