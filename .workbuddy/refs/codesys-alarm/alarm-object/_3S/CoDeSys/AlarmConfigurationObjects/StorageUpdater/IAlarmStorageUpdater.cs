namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;

internal interface IAlarmStorageUpdater
{
	EAlarmStorageVersions TargetVersion { get; }

	void PerformUpdate();
}
