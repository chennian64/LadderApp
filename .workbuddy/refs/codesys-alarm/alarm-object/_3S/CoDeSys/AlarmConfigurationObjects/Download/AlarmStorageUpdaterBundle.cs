#define DEBUG
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationObjects.StorageUpdater;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Download;

internal sealed class AlarmStorageUpdaterBundle
{
	private class AlarmStorageUpdaterComparer : IComparer<IAlarmStorageUpdater>
	{
		public int Compare(IAlarmStorageUpdater x, IAlarmStorageUpdater y)
		{
			return x.TargetVersion.CompareTo(y.TargetVersion);
		}
	}

	private List<IAlarmStorageUpdater> _lstUpdater;

	private Dictionary<EAlarmStorageVersions, IAlarmStorageUpdater> _htVersionModifyingUpdater;

	private string _stAlarmStorageFileName;

	private bool _bTblAlarmEnlargerAdded;

	internal bool ContainsUpdates => 0 < _lstUpdater.Count;

	internal ICollection<IAlarmStorageUpdater> Updates => _lstUpdater;

	internal AlarmStorageUpdaterBundle(string stAlarmStorageFileName)
	{
		_lstUpdater = new List<IAlarmStorageUpdater>();
		_htVersionModifyingUpdater = new Dictionary<EAlarmStorageVersions, IAlarmStorageUpdater>();
		_stAlarmStorageFileName = stAlarmStorageFileName;
	}

	internal void Add(EAlarmStorageVersions eTargetVersion)
	{
		Debug.Assert(EAlarmStorageVersions.Version1_Initial < eTargetVersion, $"{eTargetVersion}: unsupported version");
		IAlarmStorageUpdater alarmStorageUpdater = AlarmStorageUpdaterFactory.Instance.CreateInstance(eTargetVersion, _stAlarmStorageFileName);
		if (alarmStorageUpdater != null)
		{
			Add(alarmStorageUpdater);
		}
	}

	internal void AddTblAlarmEnlarger(int iCountLatchVariablesCurr, int iCountLatchVariablesMax)
	{
		Debug.Assert(!_bTblAlarmEnlargerAdded, "AddTblAlarmEnlarger can be only called once");
		IAlarmStorageUpdater alarmStorageUpdater = AlarmStorageUpdaterFactory.Instance.CreateInstance(_stAlarmStorageFileName, iCountLatchVariablesCurr, iCountLatchVariablesMax);
		Add(alarmStorageUpdater);
		_bTblAlarmEnlargerAdded = true;
	}

	internal void AddTblVersionUpdater()
	{
		IAlarmStorageUpdater alarmStorageUpdater = AlarmStorageUpdaterFactory.Instance.CreateVersionUpdater(_stAlarmStorageFileName);
		Add(alarmStorageUpdater);
	}

	private void Add(IAlarmStorageUpdater alarmStorageUpdater)
	{
		bool flag = false;
		EAlarmStorageVersions targetVersion = alarmStorageUpdater.TargetVersion;
		if (targetVersion == EAlarmStorageVersions.Undefined || !_htVersionModifyingUpdater.ContainsKey(targetVersion))
		{
			_lstUpdater.Add(alarmStorageUpdater);
			if (targetVersion != 0)
			{
				_htVersionModifyingUpdater.Add(targetVersion, alarmStorageUpdater);
			}
		}
	}

	internal void AddMissingUpdaters(EAlarmStorageVersions versionCurrent)
	{
		if (!ContainsUpdates)
		{
			return;
		}
		EAlarmStorageVersions eAlarmStorageVersions = EAlarmStorageVersions.Version3_TblLatchVarStrings;
		if (versionCurrent >= eAlarmStorageVersions)
		{
			return;
		}
		for (EAlarmStorageVersions eAlarmStorageVersions2 = versionCurrent + 1; eAlarmStorageVersions2 <= eAlarmStorageVersions; eAlarmStorageVersions2++)
		{
			if (!_htVersionModifyingUpdater.ContainsKey(eAlarmStorageVersions2))
			{
				Add(eAlarmStorageVersions2);
			}
		}
	}

	internal void SortUpdates()
	{
		if (ContainsUpdates)
		{
			_lstUpdater.Sort(new AlarmStorageUpdaterComparer());
		}
	}
}
