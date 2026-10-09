using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LibManObject;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class LibManHelper
{
	internal static IProject GetProjectByLibraryId(string stLibraryId)
	{
		IProject[] projects = ((IEngine)APEnvironment.Engine).Projects.Projects;
		foreach (IProject val in projects)
		{
			if (string.Compare(val.Id, stLibraryId, StringComparison.OrdinalIgnoreCase) == 0)
			{
				return val;
			}
		}
		return null;
	}

	internal static Guid FindLibMan(IProject proj, bool bRecursiv)
	{
		int handle = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		Guid activeApplication = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.ActiveApplication;
		Guid applicationLibMan = GetApplicationLibMan(handle, activeApplication);
		if (applicationLibMan != Guid.Empty && ContainsLibrary(handle, applicationLibMan, proj, bRecursiv))
		{
			return applicationLibMan;
		}
		Guid poolLibMan = GetPoolLibMan(handle);
		if (poolLibMan != Guid.Empty && ContainsLibrary(handle, poolLibMan, proj, bRecursiv))
		{
			return poolLibMan;
		}
		Guid[] projectLibMans = GetProjectLibMans(handle);
		foreach (Guid guid in projectLibMans)
		{
			if (ContainsLibrary(handle, guid, proj, bRecursiv))
			{
				return guid;
			}
		}
		return Guid.Empty;
	}

	internal static Guid GetApplicationLibMan(int nProjectHandle, Guid guidApp)
	{
		if (!((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(nProjectHandle, guidApp))
		{
			return Guid.Empty;
		}
		Guid[] subObjectGuids = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guidApp).SubObjectGuids;
		foreach (Guid guid in subObjectGuids)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid);
			if (typeof(ILibManObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				return guid;
			}
		}
		return Guid.Empty;
	}

	internal static Guid[] GetProjectLibMans(int nProjectHandle)
	{
		List<Guid> list = new List<Guid>();
		Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(nProjectHandle);
		foreach (Guid guid in allObjects)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid);
			if (typeof(ILibManObject).IsAssignableFrom(metaObjectStub.ObjectType) && metaObjectStub.ParentObjectGuid == Guid.Empty)
			{
				list.Add(guid);
			}
		}
		return list.ToArray();
	}

	internal static Guid GetPoolLibMan(int nProjectHandle)
	{
		Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(nProjectHandle);
		foreach (Guid guid in allObjects)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid);
			if (typeof(ILibManObject).IsAssignableFrom(metaObjectStub.ObjectType) && metaObjectStub.ParentObjectGuid == Guid.Empty)
			{
				return guid;
			}
		}
		return Guid.Empty;
	}

	internal static bool ContainsLibrary(int nProjectHandle, Guid guidLibMan, IProject proj, bool bRecursiv)
	{
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(nProjectHandle, guidLibMan);
		if (objectToRead != null)
		{
			IObject @object = objectToRead.Object;
			ILibManObject val = (ILibManObject)(object)((@object is ILibManObject) ? @object : null);
			if (val != null)
			{
				ILibManItem[] allLibraries = val.GetAllLibraries(bRecursiv);
				foreach (ILibManItem val2 in allLibraries)
				{
					if (val2.FileReference != null && val2.FileReference.RelativePath == proj.Path)
					{
						return true;
					}
				}
			}
		}
		return false;
	}
}
