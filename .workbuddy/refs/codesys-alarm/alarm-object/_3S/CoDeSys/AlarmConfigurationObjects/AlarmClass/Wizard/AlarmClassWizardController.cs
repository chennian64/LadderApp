using System;
using System.Collections.Generic;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.VisualObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;

internal sealed class AlarmClassWizardController : IAlarmClassWizardViewListener
{
	private IAlarmClassWizardModelListener _alarmClassWizardModelListener;

	private IAlarmClassTemplateObject _alarmClassTemplateObject;

	public IAlarmClassTemplateObject AlarmClassTemplate => _alarmClassTemplateObject;

	internal AlarmClassWizardController(IAlarmClassWizardModelListener alarmClassWizardModelListener)
	{
		_alarmClassWizardModelListener = alarmClassWizardModelListener;
	}

	public void Initialize()
	{
		//IL_012a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0136: Expected O, but got Unknown
		int handle = APEnvironment.Engine.Projects.PrimaryProject.Handle;
		Guid guid = DetermineApplicationGuid();
		List<AlarmClassTemplateWrapper> list = new List<AlarmClassTemplateWrapper>();
		Dictionary<string, object> dictionary = new Dictionary<string, object>(StringComparer.OrdinalIgnoreCase);
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(ILibManObject), Guid.Empty);
		CollectAllReferencedLibraries(allObjects, dictionary, guid);
		IVisualObjectSearchAlgorithms3 val = APEnvironment.CreateCachingVisualizationAlgorithmHelper();
		IProject[] projects = APEnvironment.Engine.Projects.Projects;
		foreach (IProject val2 in projects)
		{
			if (val2.Library && (!val2.Library || !dictionary.ContainsKey(val2.Id)))
			{
				continue;
			}
			Guid[] allObjects2 = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(val2.Handle);
			foreach (Guid guid2 in allObjects2)
			{
				IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(val2.Handle, guid2);
				if (typeof(IAlarmClassTemplateObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(val2.Handle, guid2);
					string objectPathWithContext = val.GetObjectPathWithContext(objectToRead.ProjectHandle, objectToRead.ObjectGuid, handle, guid);
					list.Add(new AlarmClassTemplateWrapper((IAlarmClassTemplateObject)objectToRead.Object, objectPathWithContext));
				}
			}
		}
		_alarmClassWizardModelListener.SetAlarmClassTemplateInstances(list);
	}

	public void TemplateChanged(IAlarmClassTemplateObject alarmClassTemplateObject)
	{
		_alarmClassTemplateObject = alarmClassTemplateObject;
	}

	private Guid DetermineApplicationGuid()
	{
		IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
		Guid result = Guid.Empty;
		if (primaryProject != null && primaryProject.SelectedSVNodes != null && 1 == primaryProject.SelectedSVNodes.Length)
		{
			List<IMetaObjectStub> list = ((IObjectManagerUtilities2)APEnvironment.ObjectMgrUtilities).FindOwningObjects(primaryProject.Handle, primaryProject.SelectedSVNodes[0].ObjectGuid, typeof(IApplicationObject));
			if (1 == list.Count)
			{
				result = list[0].ObjectGuid;
			}
		}
		return result;
	}

	private void CollectAllReferencedLibraries(ILibManNode libmannode, Dictionary<string, object> htAllReferencedLibraries)
	{
		if (libmannode.ManagedLibrary == null)
		{
			return;
		}
		string displayName = libmannode.ManagedLibrary.DisplayName;
		if (!htAllReferencedLibraries.ContainsKey(displayName))
		{
			htAllReferencedLibraries.Add(displayName, null);
		}
		foreach (ILibManNode childNode in libmannode.ChildNodes)
		{
			CollectAllReferencedLibraries(childNode, htAllReferencedLibraries);
		}
	}

	private void CollectAllReferencedLibraries(List<IObject> allLibManObjsCandidates, Dictionary<string, object> htAllReferencedLibraries, Guid gdAppl)
	{
		foreach (IObject allLibManObjsCandidate in allLibManObjsCandidates)
		{
			if (!(gdAppl == allLibManObjsCandidate.MetaObject.ParentObjectGuid) && !(Guid.Empty == allLibManObjsCandidate.MetaObject.ParentObjectGuid))
			{
				continue;
			}
			ILibManObject6 val = (ILibManObject6)(object)((allLibManObjsCandidate is ILibManObject6) ? allLibManObjsCandidate : null);
			if (val == null)
			{
				continue;
			}
			foreach (ILibManNode item in val.GetLibraryHierarchy())
			{
				CollectAllReferencedLibraries(item, htAllReferencedLibraries);
			}
		}
	}
}
