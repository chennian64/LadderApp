using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

internal interface IAlarmClassObjectEditorViewListener : IAlarmObjectEditorViewListener
{
	void PriorityChanged(byte byPriority);

	void ArchivingChanged(bool bArchiving);

	void AcknowledgeMethodChanged(AcknowledgeMethod acknowledgeMethod);

	void AcknowledgeSeparatelyChanged(bool bAcknowledgeSeparately);

	void SelectedNotificationActionsChanged(int[] selection);

	void LValueChanged(string stLValue);

	void RValueChanged(string stRValue);

	void MessageChanged(string stMessage);

	void ExecutableChanged(string stExecutable);

	void ParametersChanged(string stParameters);

	void SelectExecutable(IWin32Window owner);

	void FunctionblockInstanceChanged(string stFunctionblockInstance);

	void FunctionblockInstanceLaunchInputAssistant();
}
