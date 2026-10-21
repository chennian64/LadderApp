#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal sealed class StorageProfileUpdater
{
	private class UpgradeVersion
	{
		internal readonly Version CompilerVersion;

		internal readonly Version RequiredPluginStorageVersion;

		internal readonly Type[] AffectedTypes;

		internal UpgradeVersion(Version compilerVersion, Version requiredPluginStorageVersion, params Type[] affectedTypes)
		{
			CompilerVersion = compilerVersion;
			RequiredPluginStorageVersion = requiredPluginStorageVersion;
			AffectedTypes = affectedTypes;
		}
	}

	private readonly UpgradeVersion[] _upgradeCheckVersions = new UpgradeVersion[2]
	{
		new UpgradeVersion(new Version(3, 5, 6, 20), new Version(3, 5, 6, 0), typeof(AlarmClassObject), typeof(AlarmGroupObject), typeof(AlarmConfigurationObject)),
		new UpgradeVersion(new Version(3, 5, 8, 0), new Version(3, 5, 8, 0), typeof(AlarmGroupObject))
	};

	private readonly int _iProjectHandle;

	internal StorageProfileUpdater(int iProjectHandle)
	{
		_iProjectHandle = iProjectHandle;
	}

	internal void TryUpgradeIfNecessary(CompilerVersionChangingEventArgs args)
	{
		string text = null;
		Profile val = null;
		if (!((IObjectManager7)APEnvironment.ObjectMgr).GetProfile(_iProjectHandle, ref val, ref text))
		{
			return;
		}
		Guid guid = new Guid("{3C90B672-65CE-4998-B4D1-9F5CA3ACF41E}");
		VersionConstraint versionConstraint = val.GetVersionConstraint(guid);
		if (versionConstraint is NewestVersionConstraint)
		{
			return;
		}
		ExactVersionConstraint val2 = (ExactVersionConstraint)(object)((versionConstraint is ExactVersionConstraint) ? versionConstraint : null);
		if (val2 == null)
		{
			return;
		}
		bool flag = false;
		UpgradeVersion[] upgradeCheckVersions = _upgradeCheckVersions;
		foreach (UpgradeVersion upgradeVersion in upgradeCheckVersions)
		{
			if (!(((CompilerVersionEventArgsBase)args).NewCompilerVersion >= upgradeVersion.CompilerVersion) || !(((CompilerVersionEventArgsBase)args).PreviousCompilerVersion < upgradeVersion.CompilerVersion) || !(val2.Version < upgradeVersion.RequiredPluginStorageVersion))
			{
				continue;
			}
			List<IMetaObjectStub> upgradeAffectedObjects = GetUpgradeAffectedObjects(upgradeVersion.AffectedTypes);
			if (0 >= upgradeAffectedObjects.Count)
			{
				continue;
			}
			if (!flag)
			{
				flag = true;
				if (!APEnvironment.ObjectMgr.UpgradeStorageProfileWithUserInteraction(_iProjectHandle, upgradeAffectedObjects[0].ObjectGuid))
				{
					args.Cancel(new Exception(Strings.CancelledUpdateCompilerVersionDueToStorageProfile));
					break;
				}
			}
			TouchObjects(upgradeAffectedObjects);
		}
	}

	private void TouchObjects(List<IMetaObjectStub> affectedObjs)
	{
		Debug.Assert(affectedObjs != null, "affectedObjs != null");
		foreach (IMetaObjectStub affectedObj in affectedObjs)
		{
			IMetaObject val = null;
			try
			{
				val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(affectedObj.ProjectHandle, affectedObj.ObjectGuid);
			}
			catch
			{
			}
			finally
			{
				if (val != null)
				{
					((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
				}
			}
		}
	}

	private List<IMetaObjectStub> GetUpgradeAffectedObjects(Type[] types)
	{
		List<IMetaObjectStub> list = new List<IMetaObjectStub>();
		foreach (Type t in types)
		{
			list.AddRange(FindObjectsByType(_iProjectHandle, t));
		}
		return list;
	}

	internal IEnumerable<IMetaObjectStub> FindObjectsByType(int projectHandle, Type t)
	{
		Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(projectHandle);
		foreach (Guid guid in allObjects)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, guid);
			if (t.IsAssignableFrom(metaObjectStub.ObjectType))
			{
				yield return metaObjectStub;
			}
		}
	}
}
