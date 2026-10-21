using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

internal interface IDatabaseFileAlarmStorageObjectEditorModelListener : IAlarmObjectEditorModelListener
{
	void SetFocus(EditorPosition position);

	void SetEnabled(EditorPosition position, bool bEnable);

	void SubDirectoryChanged(string stSubDirectory);

	void LimitChanged(FileLimit limit);

	void CircularBufferChanged(bool bCircularBuffer);

	void CountRecordsChanged(ulong ulCountRecords);

	void StorageSizeChanged(ulong ulSize);

	void SetStorageSizeUnits(StorageSizeUnit[] units);

	void StorageSizeUnitChanged(StorageSizeUnit unit);
}
