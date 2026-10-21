using System;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal interface IAlarmObjectEditorViewListener
{
	string Description { get; }

	string Caption { get; }

	bool CanExecuteStandardCommand(Guid commandGuid);

	void ExecuteStandardCommand(Guid commandGuid);

	void PresentationLayerDisposed();

	void FocusGot(string stControl, int iCaretPosition);

	void FocusGot(EmbeddedSubelement eWhichTable, int iRow, int iColumn, int iCaretPosition);
}
