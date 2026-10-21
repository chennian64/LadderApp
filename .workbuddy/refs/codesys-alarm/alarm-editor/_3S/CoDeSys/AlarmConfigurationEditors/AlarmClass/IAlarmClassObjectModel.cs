using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

internal interface IAlarmClassObjectModel
{
	IAlarmClassObject AlarmClassObjectToModify { get; }

	AlarmNotificationTreeTableModel AlarmNotificationTreeTableModel { get; }

	DisplayOptionsTreeTableModel DisplayOptionsTreeTableModel { get; }

	AdditionalParameterStructureTreeTableModel AdditionalParameterStructureTreeTableModel { get; }

	IAlarmNotifiable SelectedAlarmNotifiable { get; }

	void SetTableModels(AlarmNotificationTreeTableModel alarmNotificationTreeTableModel, DisplayOptionsTreeTableModel displayOptionsTreeTableModel);

	void HandleAlarmNotifableChanged(IAlarmNotifiable alarmNotifiable);

	void SelectedNotificationActionsChanged(int[] selection);

	void ShowParameterStructure(ICallNotifiable callNotifiable, string stFunctionblockInstance, int iRow, out IStructureComponentAssignment[] structureComponentAssignments, out string stAdditionalParameterStructure);

	void ExecuteUndoableAction(IUndoableAction undoableAction);
}
