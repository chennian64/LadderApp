using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

internal interface IAlarmClassObjectEditorModelListener : IAlarmObjectEditorModelListener
{
	void InitializeIntellisenseVariableNotifiable(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategoriesLValue, IInputAssistantCategory[] inputAssistantCategoriesRValue, IInputAssistantCategory[] intellisenseCategories);

	void InitializeIntellisenseCallNotifiable(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intellisenseCategories);

	void PriorityChanged(byte byPriority);

	void ArchivingChanged(bool bArchiving);

	void SetFocus(EditorPosition position);

	void FocusCell(int iRow, int iCol);

	void SetAcknowledgeMethods(AcknowledgeMethod[] acknowledgeMethods);

	void AcknowledgeMethodChanged(AcknowledgeMethod acknowledgeMethod);

	void AcknowledgeSeparatelyChanged(bool bAcknowledgeSeparately);

	void SetTableModel(AlarmNotificationTreeTableModel tableModel);

	void SelectAll();

	void SetTableModel(DisplayOptionsTreeTableModel tableModel);

	void BeginUpdate(AlarmNotificationTreeTableModel tableModel);

	void EndUpdate(AlarmNotificationTreeTableModel tableModel);

	void ActivateDetailView(SubObject detailView, IAlarmNotifiable alarmNotifiable);

	void ShowWaitCursor(bool bWaitCursor);

	void LValueChanged(string stLValue);

	void RValueChanged(string stRValue);

	void MessageChanged(string stMessage);

	void ExecutableChanged(string stExecutable);

	void ParametersChanged(string stParameters);

	void FunctionblockInstanceChanged(string stFunctionblockInstance);

	void AdditionalParameterStructureChanged(string stStructure);

	void SetTableModel(AdditionalParameterStructureTreeTableModel tableModel);

	void SetAdditionalParameterStructureError(string stErrorMsg);
}
