#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater.Impl;

namespace _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;

internal sealed class AlarmStorageUpdaterFactory
{
	private static AlarmStorageUpdaterFactory s_Instance;

	internal static AlarmStorageUpdaterFactory Instance
	{
		get
		{
			if (s_Instance == null)
			{
				s_Instance = new AlarmStorageUpdaterFactory();
			}
			return s_Instance;
		}
	}

	private AlarmStorageUpdaterFactory()
	{
	}

	internal IAlarmStorageUpdater CreateInstance(EAlarmStorageVersions version, string stAlarmStorageFileName)
	{
		IAlarmStorageUpdater result = null;
		switch (version)
		{
		case EAlarmStorageVersions.Version2_TblRootPages:
			result = new TblAlarmEnlarger(stAlarmStorageFileName, 2, 2);
			break;
		case EAlarmStorageVersions.Version3_TblLatchVarStrings:
			result = new TblLatchVarStringsCreator(stAlarmStorageFileName);
			break;
		default:
			Debug.Assert(condition: false, $"{version} missing in AlarmStorageUpdaterFactory.CreateInstance");
			break;
		}
		return result;
	}

	internal IAlarmStorageUpdater CreateInstance(string stAlarmStorageFileName, int iCountLatchVariablesCurr, int iCountLatchVariablesMax)
	{
		return new TblAlarmEnlarger(stAlarmStorageFileName, iCountLatchVariablesCurr, iCountLatchVariablesMax);
	}

	internal IAlarmStorageUpdater CreateVersionUpdater(string stAlarmStorageFileName)
	{
		return new TblVersionUpdater(stAlarmStorageFileName);
	}
}
