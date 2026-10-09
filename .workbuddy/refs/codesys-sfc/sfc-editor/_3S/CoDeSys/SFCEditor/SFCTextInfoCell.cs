using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCEditor;

public class SFCTextInfoCell : SFCTextCell
{
	public override bool UserCanSelect => false;

	public SFCTextInfoCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return null;
	}
}
