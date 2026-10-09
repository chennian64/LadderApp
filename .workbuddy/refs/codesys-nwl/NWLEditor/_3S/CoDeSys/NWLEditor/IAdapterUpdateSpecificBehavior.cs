using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterUpdateSpecificBehavior
{
	void SafetySpecificUpdate(GfxEdControl gfxEdControl, INetwork[] inwl, INetwork[] inwlOld, int xNetworkWidth, int iHeight, bool bMarkEverythingAsChanged);

	GfxCell CreateNetworkCell(GfxEdControl gfxEdControl, INetwork[] inwl, INetwork[] inwlOld, int i, int iNetwork, NetworkOperation nwop, int iHeight, int xNetworkWidth, ref int y);

	GfxCell FindCell(long nIdToFind, GfxCell cell);
}
