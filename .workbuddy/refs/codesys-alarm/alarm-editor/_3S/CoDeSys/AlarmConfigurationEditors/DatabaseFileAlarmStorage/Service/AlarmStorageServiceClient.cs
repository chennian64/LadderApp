using System;
using System.Text;
using System.Threading;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Service;

internal sealed class AlarmStorageServiceClient
{
	private const int COMMAND_GROUP_ALARM_MANAGER = 24;

	private const ushort ERRCODE_SQLITE_BUSY = 30435;

	private const ushort ERRCODE_OK = 0;

	private const int COUNT_RETRIES = 50;

	private IOnlineDevice _onlineDevice;

	private ByteOrder _byteOrder;

	private IMetaObjectStub _mosAppl;

	private Guid _gdAppl;

	internal void Initialize(IOnlineDevice onlineDevice, IMetaObjectStub mosAppl)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		_onlineDevice = onlineDevice;
		_mosAppl = mosAppl;
		_gdAppl = mosAppl.ObjectGuid;
		_byteOrder = Utils.GetByteOrder(_gdAppl);
	}

	private bool GetMinMaxTimestamps(out long lMinTimestamp, out long lMaxTimestamp, out int iCountAlarms, out bool bTableIsEmpty, out ushort usReturnCode)
	{
		bool result = false;
		lMinTimestamp = 0L;
		lMaxTimestamp = 0L;
		iCountAlarms = 0;
		bTableIsEmpty = true;
		usReturnCode = 0;
		ITaggedServiceWriter val = _onlineDevice.CreateService(24L, 132);
		IDataNodeWriter obj = ((IComplexNodeWriter)val).AddDataTag(1, ContentAlignment.Align40);
		obj.Write(_mosAppl.Name, Encoding.ASCII);
		obj.AlignWithFillByte((byte)0);
		IServiceReader val2 = _onlineDevice.ExecuteService((IServiceWriter)(object)val);
		IServiceTagEnumerator enumerator = val2.GetEnumerator();
		try
		{
			while (enumerator.MoveNext())
			{
				IServiceTagReader current = enumerator.Current;
				switch (current.TagId)
				{
				case 1:
					result = true;
					usReturnCode = current.ReadUShort();
					break;
				case 35:
					lMinTimestamp = current.ReadLong();
					lMaxTimestamp = current.ReadLong();
					iCountAlarms = current.ReadInt();
					bTableIsEmpty = 1 == current.ReadByte();
					break;
				}
			}
			return result;
		}
		finally
		{
			if (val2 != null)
			{
				val2.Close();
			}
		}
	}

	internal void GetMinMaxTimestamps(out long lMinTimestamp, out long lMaxTimestamp, out int iCountAlarms, out bool bTableIsEmpty)
	{
		lMinTimestamp = 0L;
		lMaxTimestamp = 0L;
		iCountAlarms = 0;
		bTableIsEmpty = true;
		ushort usReturnCode = 30435;
		int num = 0;
		while (30435 == usReturnCode && num < 50)
		{
			if (!GetMinMaxTimestamps(out lMinTimestamp, out lMaxTimestamp, out iCountAlarms, out bTableIsEmpty, out usReturnCode))
			{
				throw new Exception(Strings.AlarmStorageExportGetMinMaxTimestampsNoResponse_Error);
			}
			if (30435 == usReturnCode)
			{
				Thread.Sleep(50);
				num++;
			}
		}
		if (30435 == usReturnCode)
		{
			throw new Exception(Strings.AlarmStorageExportGetMinMaxTimestampsBusy_Error);
		}
		if (usReturnCode != 0)
		{
			throw new Exception(string.Format(Strings.AlarmStorageExportGetMinMaxTimestamps_Error, usReturnCode));
		}
	}

	private bool Read(long lFromTimestamp, long lToTimestamp, bool bReadAscending, bool bCallContinueReading, short sMaxRowsToRead, IAlarmStorageServiceClientConsumer consumer, out int iEffectiveNumberOfRowsRead, out ushort usReturnCode)
	{
		bool result = false;
		usReturnCode = 0;
		iEffectiveNumberOfRowsRead = 0;
		ITaggedServiceWriter val = _onlineDevice.CreateService(24L, 133);
		IDataNodeWriter obj = ((IComplexNodeWriter)val).AddDataTag(1, ContentAlignment.Align40);
		obj.Write(_mosAppl.Name, Encoding.ASCII);
		obj.AlignWithFillByte((byte)0);
		IDataNodeWriter obj2 = ((IComplexNodeWriter)val).AddDataTag(8, ContentAlignment.Align40);
		obj2.Write(sMaxRowsToRead);
		obj2.AlignWithFillByte((byte)0);
		IDataNodeWriter obj3 = ((IComplexNodeWriter)val).AddDataTag(7, ContentAlignment.Align40);
		obj3.Write(lFromTimestamp);
		obj3.Write(lToTimestamp);
		obj3.Write(Convert.ToByte(bReadAscending));
		obj3.Write(Convert.ToByte(bCallContinueReading));
		obj3.AlignWithFillByte((byte)0);
		IServiceReader val2 = _onlineDevice.ExecuteService((IServiceWriter)(object)val);
		IServiceTagEnumerator enumerator = val2.GetEnumerator();
		IServiceTagEnumerator val3 = null;
		IServiceTagReader val4 = null;
		bool flag = false;
		try
		{
			while (enumerator.MoveNext())
			{
				IServiceTagReader current = enumerator.Current;
				switch (current.TagId)
				{
				case 1:
					flag = true;
					usReturnCode = current.ReadUShort();
					break;
				case 36:
					iEffectiveNumberOfRowsRead = current.ReadShort();
					consumer.LatchVarCountRead(current.ReadByte());
					result = 1 == current.ReadByte();
					break;
				case 132:
					consumer.BeforeNewAlarm();
					val3 = current.GetEnumerator();
					while (val3.MoveNext())
					{
						val4 = val3.Current;
						switch (val4.TagId)
						{
						case 33:
							consumer.TimestampLastRead(val4.ReadLong());
							consumer.TimestampActiveRead(val4.ReadLong());
							consumer.TimestampInactiveRead(val4.ReadLong());
							consumer.TimestampAcknowledgeRead(val4.ReadLong());
							consumer.TriggerValueRead(val4.ReadULong());
							consumer.AlarmGroupIDRead(val4.ReadUInt());
							consumer.AlarmIDRead(val4.ReadUInt());
							consumer.StateRead(val4.ReadByte());
							consumer.TriggerTypeRead(val4.ReadByte());
							break;
						case 34:
						{
							short iWhichLatchVariable = val4.ReadShort();
							byte byType = (byte)val4.ReadUShort();
							ulong ulValue = val4.ReadULong();
							consumer.LatchVarRead(iWhichLatchVariable, ulValue, byType);
							break;
						}
						}
					}
					break;
				}
			}
			consumer.AfterLastAlarm();
		}
		finally
		{
			if (val2 != null)
			{
				val2.Close();
			}
		}
		if (!flag)
		{
			throw new Exception(Strings.AlarmStorageExportReadNoResponse_Error);
		}
		return result;
	}

	private bool Read(long lFromTimestamp, long lToTimestamp, bool bReadAscending, bool bCallContinueReading, short sMaxRowsToRead, out int iEffectiveNumberOfRowsRead, IAlarmStorageServiceClientConsumer consumer)
	{
		iEffectiveNumberOfRowsRead = 0;
		bool result = false;
		ushort usReturnCode = 30435;
		int num = 0;
		while (30435 == usReturnCode && num < 50)
		{
			result = Read(lFromTimestamp, lToTimestamp, bReadAscending, bCallContinueReading, sMaxRowsToRead, consumer, out iEffectiveNumberOfRowsRead, out usReturnCode);
			if (30435 == usReturnCode)
			{
				Thread.Sleep(50);
				num++;
			}
		}
		if (30435 == usReturnCode)
		{
			throw new Exception(Strings.AlarmStorageExportReadBusy_Error);
		}
		if (usReturnCode != 0)
		{
			throw new Exception(string.Format(Strings.AlarmStorageExportRead_Error, usReturnCode));
		}
		return result;
	}

	internal bool Read(long lFromTimestamp, long lToTimestamp, bool bReadAscending, short sMaxRowsToRead, IAlarmStorageServiceClientConsumer consumer, out int iEffectiveNumberOfRowsRead)
	{
		return Read(lFromTimestamp, lToTimestamp, bReadAscending, bCallContinueReading: false, sMaxRowsToRead, out iEffectiveNumberOfRowsRead, consumer);
	}

	internal bool ContinueReading(long lFromTimestamp, long lToTimestamp, bool bReadAscending, short sMaxRowsToRead, IAlarmStorageServiceClientConsumer consumer, out int iEffectiveNumberOfRowsRead)
	{
		return Read(lFromTimestamp, lToTimestamp, bReadAscending, bCallContinueReading: true, sMaxRowsToRead, out iEffectiveNumberOfRowsRead, consumer);
	}
}
