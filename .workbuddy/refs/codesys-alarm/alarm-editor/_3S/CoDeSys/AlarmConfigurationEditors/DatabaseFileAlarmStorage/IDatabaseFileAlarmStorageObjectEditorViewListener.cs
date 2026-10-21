using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

internal interface IDatabaseFileAlarmStorageObjectEditorViewListener : IAlarmObjectEditorViewListener
{
	void SubDirectoryChanged(string stSubDirectory);

	void LimitChanged(FileLimit limit);

	void CountRecordsChanged(ulong ulCountRecords);

	void StorageSizeChanged(ulong ulSize);

	void StorageSizeUnitChanged(StorageSizeUnit unit);
}
