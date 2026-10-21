namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Service;

internal interface IAlarmStorageServiceClientConsumer
{
	void TimestampLastRead(long lTimestamp);

	void TimestampActiveRead(long lTimestamp);

	void TimestampInactiveRead(long lTimestamp);

	void TimestampAcknowledgeRead(long lTimestamp);

	void TriggerValueRead(ulong ulValue);

	void TriggerTypeRead(byte byType);

	void AlarmIDRead(uint uiID);

	void AlarmGroupIDRead(uint uiID);

	void StateRead(byte byState);

	void LatchVarRead(int iWhichLatchVariable, ulong ulValue, byte byType);

	void LatchVarCountRead(int iCountLatchVariables);

	void BeforeNewAlarm();

	void AfterLastAlarm();

	void Cleanup();
}
