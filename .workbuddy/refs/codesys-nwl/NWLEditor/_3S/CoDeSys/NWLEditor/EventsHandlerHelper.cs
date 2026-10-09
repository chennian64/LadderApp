using System;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

public class EventsHandlerHelper
{
	private EventHandler<GfxCellTextChangedEventArgs> _ehTextChanged;

	private EventHandler _ehDoubleClick;

	public EventHandler<GfxCellTextChangedEventArgs> TextChangedHandler => _ehTextChanged;

	public EventHandler DoubleClickHandler => _ehDoubleClick;

	public EventsHandlerHelper(EventHandler<GfxCellTextChangedEventArgs> ehTextChanged, EventHandler ehDoubleClick)
	{
		_ehTextChanged = ehTextChanged;
		_ehDoubleClick = ehDoubleClick;
	}
}
