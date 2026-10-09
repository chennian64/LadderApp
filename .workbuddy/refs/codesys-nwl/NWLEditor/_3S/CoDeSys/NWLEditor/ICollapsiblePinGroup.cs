using System;

namespace _3S.CoDeSys.NWLEditor;

internal interface ICollapsiblePinGroup
{
	bool CollapseEnabled { get; }

	event EventHandler<BoxPinGroupEventArgs> StateToggled;

	void SetState(GroupState state);

	void ToggleState();
}
