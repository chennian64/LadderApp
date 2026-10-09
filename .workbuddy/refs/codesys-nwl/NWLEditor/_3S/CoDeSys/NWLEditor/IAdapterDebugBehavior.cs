using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterDebugBehavior
{
	void AttachBreakpointManagerEvents();

	void DetachBreakpointManagerEvents();

	void AttachOnlineManagerEvents();

	void DetachOnlineManagerEvents();

	void PickBreakpoints(OnlineState onlineState);

	void ShowBreakpoint(INetwork inw);

	void ShowImplicitReturnPosition(GfxCell cellNetwork);

	void ShowCurrentStatement();
}
