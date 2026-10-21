using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

internal interface IDatabaseFileAlarmStorageObjectModel
{
	IDatabaseFileAlarmStorageObject DatabaseFileAlarmStorageObjectToModify { get; }
}
