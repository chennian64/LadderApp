using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

internal interface IAlarmGroupObjectEditorViewListener : IAlarmObjectEditorViewListener
{
	void DeactivationChanged(string stDeactivation);

	void SelectedAlarmsChanged(int[] selection);

	void StorageObjectChanged(IAlarmStorageObject storageObject);

	void TextListChanged(ITextListAdapter textListAdapter);

	void SortingChanged(int iSortColumn);

	void ObservedExpressionChanged(ObservationType observationType, string stExpression);

	void CompareOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void CompareExpressionChanged(ObservationType observationType, string stExpression);

	void HysteresisExpressionChanged(ObservationType observationType, string stExpression);

	void LowerBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void LowerBoundExpressionChanged(ObservationType observationType, string stExpression);

	void UpperBoundOperatorChanged(ObservationType observationType, OperatorAdapter operatorAdapter);

	void UpperBoundExpressionChanged(ObservationType observationType, string stExpression);

	void AddLatchVariable();

	void RemoveLatchVariable(int iSelectedLatchVarIndex);

	void AddMessage();

	void RemoveMessage(int iSelectedMessageIndex);
}
