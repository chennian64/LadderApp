using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

internal interface IAlarmGroupObjectEditorModelListener : IAlarmObjectEditorModelListener
{
	void InitializeIntellisenseDeactivationAlarmGroup(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories);

	void InitializeIntellisenseDigitalObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories);

	void InitializeIntellisenseNumericObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories);

	void InitializeIntellisenseAnyTypeObservation(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories);

	void DeactivationChanged(string stDeactivation);

	void SetFocus(EditorPosition position);

	void FocusCell(int iRow, int iCol);

	void SetTableModel(AlarmTreeTableModel tableModel);

	void SelectAll();

	void ActivateDetailView(SubObject detailView, IObservationType observationType);

	void SetTextListNames(ITextListAdapter[] textListAdapter);

	void SetTextListName(ITextListAdapter textListAdapter);

	void BeginUpdate(AlarmTreeTableModel tableModel);

	void EndUpdate(AlarmTreeTableModel tableModel);

	void SetStorageObjects(IAlarmStorageObject[] storageObjects);

	void StorageObjectChanged(IAlarmStorageObject storageObject);

	void StorageObjectNotFound(string stErrMsg);

	void ShowWaitCursor(bool bWaitCursor);

	void SetUserInputCallback(UserInputCallback callback);

	void SetSupportedOperators(IExpressionObservation expressionObservation, OperatorAdapter[] operatorAdapter);

	void ObservedExpressionChanged(ObservationType observationType, string stExpression);

	void CompareOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void CompareExpressionChanged(ObservationType observationType, string stExpression);

	void HysteresisExpressionChanged(ObservationType observationType, string stExpression);

	void SetSupportedOperators(IAreaObservation areaObservation, OperatorAdapter[] lowerBoundsOperators, OperatorAdapter[] upperBoundsOperators);

	void LowerBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void LowerBoundExpressionChanged(ObservationType observationType, string stExpression);

	void UpperBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void UpperBoundExpressionChanged(ObservationType observationType, string stExpression);
}
