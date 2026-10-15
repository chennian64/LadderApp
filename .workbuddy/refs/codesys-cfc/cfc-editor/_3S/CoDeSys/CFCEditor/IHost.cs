using System;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.OnlineUI;

namespace _3S.CoDeSys.CFCEditor;

internal interface IHost
{
	int ProjectHandle { get; }

	Guid ObjectGuid { get; }

	ICFCImplementationObject ImplementationObject { get; }

	ICFCRoutingImplementationObject RoutingImplementationObject { get; }

	ICFCParameterImplementationObject ParameterImplementationObject { get; }

	long[] SelectedPageIds { get; set; }

	OnlineState OnlineState { get; }

	ItemType SelectedToolBoxItem { get; }

	ICFCCustomToolBoxItem SelectedCustomToolBoxItem { get; }

	AdviseToRoutingMode AdviseRoutingMode { get; }

	Guid? SelectedGroup { get; set; }

	bool AttemptToModify();

	ICFCImplementationObject GetReducedImplementationObject(bool includePage);

	ICFCImplementationObject GetImplementationObjectFromEditor(IEditor editor);

	void BeginCompoundAction();

	void EndCompoundAction();

	void PerformAction(IUndoableAction action, bool recordForUndo, bool restoreOldSelection, bool bStructuralChanges = true);

	void PerformActions(ICommandExecutor executor, bool bRecordForUndo, bool restoreOldSelection);

	IDataObject CreateDataObject(ICFCItem[] items, string format);

	ICFCItem[] ExtractFromDataObject(IDataObject dataObject, string format);

	ItemType ToolBoxItemFromDataObject(IDataObject dataObject);

	void SelectPointerTool();

	void RaiseSelectionChanged(CFCSelectionChangedEventArgs e);

	ICFCImplementationObject GetNeutralImplementationObject();
}
