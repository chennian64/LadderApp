#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{637D748A-272B-449a-AD3C-35E01D938D85}")]
[StorageVersion("3.3.0.0")]
public class ClipboardSelection : GenericObject2
{
	[DefaultSerialization("Elements")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private LList<ISFCElement> _elements = new LList<ISFCElement>();

	[DefaultSerialization("UnselectedBranch")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bUnselectedBranch;

	private bool _bActionsOnly = true;

	private int _nProjectHandle;

	private Guid _guidObject;

	public bool UnselectedBranch
	{
		get
		{
			return _bUnselectedBranch;
		}
		set
		{
			_bUnselectedBranch = value;
		}
	}

	public ISFCElement[] Elements
	{
		get
		{
			if (_elements.Count > 0)
			{
				return _elements.ToArray();
			}
			return null;
		}
	}

	public string DataId
	{
		get
		{
			if (_bActionsOnly)
			{
				return Common.CLIPBOARDDATA_SFCACTIONLIST;
			}
			return Common.CLIPBOARDDATA_SFCSEGMENT;
		}
	}

	public ClipboardSelection()
	{
	}

	public ClipboardSelection(int nProjectHandle, Guid guidObject)
	{
		_nProjectHandle = nProjectHandle;
		_guidObject = guidObject;
	}

	public void AddElement(ISFCElement element)
	{
		//IL_0177: Unknown result type (might be due to invalid IL or missing references)
		//IL_017d: Invalid comparison between Unknown and I4
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Expected I4, but got Unknown
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		if (!typeof(ISFCActionAssociation).IsAssignableFrom(((object)element).GetType()))
		{
			_bActionsOnly = false;
		}
		IEmbeddedObjectsReferenceCollector val = APEnvironment.CreateSFCEmbeddedObjectsReferenceCollector();
		val.Initialize(_nProjectHandle, _guidObject, (ObjectsCollectorModes)23, true);
		element.Accept((ISFCElementVisitor)(object)val);
		foreach (ISFCObjectReference item in val.References.ToHashSet(new RefGuidComparer()))
		{
			ISFCStep step = item.Step;
			ISFCStep2 val2 = (ISFCStep2)(object)((step is ISFCStep2) ? step : null);
			if (val2 != null)
			{
				IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(_nProjectHandle, item.ObjectGuid);
				if (objectToRead != null)
				{
					object obj = ((ICloneable)objectToRead.Object).Clone();
					IObject val3 = (IObject)((obj is IObject) ? obj : null);
					IObjectProperty[] properties = objectToRead.Properties;
					SFCReferencedObjectType refType = item.RefType;
					switch ((int)refType)
					{
					case 0:
						val2.EmbeddedMainAction = val3;
						val2.EmbeddedMainActionProperties.Clear();
						((LList<IObjectProperty>)val2.EmbeddedMainActionProperties).AddRange(properties);
						break;
					case 1:
						val2.EmbeddedEntryAction = val3;
						val2.EmbeddedEntryActionProperties.Clear();
						((LList<IObjectProperty>)val2.EmbeddedEntryActionProperties).AddRange(properties);
						break;
					case 2:
						val2.EmbeddedExitAction = val3;
						val2.EmbeddedExitActionProperties.Clear();
						((LList<IObjectProperty>)val2.EmbeddedExitActionProperties).AddRange(properties);
						break;
					}
				}
			}
			else if (item.Transition is ISFCTransition2)
			{
				ISFCTransition transition = item.Transition;
				ISFCTransition2 val4 = (ISFCTransition2)(object)((transition is ISFCTransition2) ? transition : null);
				Debug.Assert((int)item.RefType == 4);
				IMetaObject objectToRead2 = APEnvironment.ObjectMgr.GetObjectToRead(_nProjectHandle, item.ObjectGuid);
				if (objectToRead2 != null)
				{
					object obj2 = ((ICloneable)objectToRead2.Object).Clone();
					IObject embeddedTransition = (IObject)((obj2 is IObject) ? obj2 : null);
					IObjectProperty[] properties2 = objectToRead2.Properties;
					val4.EmbeddedTransition = embeddedTransition;
					val4.EmbeddedTransitionProperties.Clear();
					((LList<IObjectProperty>)val4.EmbeddedTransitionProperties).AddRange(properties2);
				}
			}
		}
		_elements.Add(element);
	}
}
