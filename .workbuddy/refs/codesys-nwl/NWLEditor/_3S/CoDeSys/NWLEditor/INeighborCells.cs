using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal interface INeighborCells
{
	GfxCell LeftCell { get; set; }

	GfxCell RightCell { get; set; }

	GfxCell UpperCell { get; set; }

	GfxCell LowerCell { get; set; }
}
