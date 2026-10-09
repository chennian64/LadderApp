using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{FFE28A0D-D625-4244-83CC-C873A2EB9ACE}")]
[StorageVersion("3.3.0.0")]
public class SFCItem : GenericObject2, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	protected static readonly IInputAssistantCategory[] INPUT_ASSISTANT_CATEGORIES_TIMES = INPUT_ASSISTANT_CATEGORIES_TRANS;

	protected static readonly IInputAssistantCategory[] INPUT_ASSISTANT_CATEGORIES_JUMPS = (IInputAssistantCategory[])(object)new IInputAssistantCategory[1]
	{
		new SFCJumpLabelsInputAssistantCategory()
	};

	protected static readonly IInputAssistantCategory[] INPUT_ASSISTANT_CATEGORIES_QUALIFIERS = (IInputAssistantCategory[])(object)new IInputAssistantCategory[1]
	{
		new QualifierInputAssistantCategory()
	};

	[DefaultSerialization("Id")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected long _id = -1L;

	[DefaultSerialization("IdParent")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected long _idParent = -1L;

	private WeakMulticastDelegate _ehIdChanged;

	protected static IInputAssistantCategory[] INPUT_ASSISTANT_CATEGORIES_TRANS
	{
		get
		{
			//IL_001c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0026: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[2];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)1, false);
			val.CallbackVariable = new AcceptVariableEventHandler(OnTransitionInputAssistantVariableAccept);
			array[0] = (IInputAssistantCategory)val;
			array[1] = new LocalObjectsInputAssistantCategory(TransitionFilter);
			return (IInputAssistantCategory[])(object)array;
		}
	}

	protected static IInputAssistantCategory[] INPUT_ASSISTANT_CATEGORIES_ACTIONS
	{
		get
		{
			//IL_001c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0026: Expected O, but got Unknown
			IInputAssistantCategory[] array = new IInputAssistantCategory[2];
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)1, false);
			val.CallbackVariable = new AcceptVariableEventHandler(OnActionInputAssistantVariableAccept);
			array[0] = (IInputAssistantCategory)val;
			array[1] = new LocalObjectsInputAssistantCategory(ActionFilter);
			return (IInputAssistantCategory[])(object)array;
		}
	}

	public virtual long Id
	{
		get
		{
			return _id;
		}
		set
		{
			//IL_001a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0024: Expected O, but got Unknown
			if (_id != value)
			{
				long id = _id;
				_id = value;
				OnIdChanged(new SFCItemIdChangedEventArgs((ISFCItem)(object)this, id));
			}
		}
	}

	public long IdParent
	{
		get
		{
			return _idParent;
		}
		set
		{
			_idParent = value;
		}
	}

	public long IDVOID => -1L;

	public virtual ISFCElement Element => null;

	public virtual IInputAssistantCategory[] InputAssistantCategories => null;

	public event SFCItemIdChangedEventHandler IdChanged
	{
		add
		{
			_ehIdChanged = WeakMulticastDelegate.CombineUnique(_ehIdChanged, (Delegate)(object)value);
		}
		remove
		{
			_ehIdChanged = WeakMulticastDelegate.Remove(_ehIdChanged, (Delegate)(object)value);
		}
	}

	internal static bool OnActionInputAssistantVariableAccept(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Invalid comparison between Unknown and I4
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Invalid comparison between Unknown and I4
		if (variable == null)
		{
			return false;
		}
		if ((int)variable.Type.Class == 26 && (int)((IArrayType)/*isinst with value type is only supported in some contexts*/).Base.Class == 0)
		{
			return true;
		}
		if ((int)variable.Type.Class != 0 && (int)variable.Type.Class != 28)
		{
			return false;
		}
		if (variable.HasAttribute("transition") || variable.HasAttribute("property"))
		{
			return false;
		}
		if (variable.GetFlag((VarFlag)2))
		{
			return false;
		}
		return true;
	}

	internal static bool OnTransitionInputAssistantVariableAccept(IPreCompileContext pcc, ISignature signature, IVariable variable, ISignature signTopLevel, ISignature signCurrent)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Invalid comparison between Unknown and I4
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Invalid comparison between Unknown and I4
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Invalid comparison between Unknown and I4
		//IL_00b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Invalid comparison between Unknown and I4
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ca: Invalid comparison between Unknown and I4
		//IL_00dc: Unknown result type (might be due to invalid IL or missing references)
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		if (variable == null)
		{
			return false;
		}
		if ((int)variable.Type.Class == 26 && (int)((IArrayType)/*isinst with value type is only supported in some contexts*/).Base.Class == 0)
		{
			return true;
		}
		if ((int)variable.Type.Class == 26 && (int)((IArrayType)/*isinst with value type is only supported in some contexts*/).Base.Class == 28)
		{
			IType type = variable.Type;
			IType @base = ((IArrayType)((type is IArrayType) ? type : null)).Base;
			IUserdefType val = (IUserdefType)(object)((@base is IUserdefType) ? @base : null);
			ISignature signature2 = ((ICompileContextCommon)pcc).GetSignature(((object)val).ToString());
			if (signature2 != null)
			{
				IVariable[] all = signature2.All;
				for (int i = 0; i < all.Length; i++)
				{
					if ((int)all[i].Type.Class == 0)
					{
						return true;
					}
				}
			}
		}
		if ((int)variable.Type.Class != 0 && (int)variable.Type.Class != 28 && ((int)variable.Type.Class != 26 || (int)((IArrayType)/*isinst with value type is only supported in some contexts*/).Base.Class != 0))
		{
			return false;
		}
		if (variable.HasAttribute("transition") || variable.HasAttribute("property"))
		{
			return false;
		}
		return true;
	}

	public virtual string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	protected virtual void OnIdChanged(SFCItemIdChangedEventArgs e)
	{
		if (_ehIdChanged != null)
		{
			_ehIdChanged.Invoke(this, e);
		}
	}

	protected static bool TransitionFilter(int nProjectHandle, Guid objectGuid)
	{
		if (APEnvironment.ObjectMgr.ExistsObject(nProjectHandle, objectGuid))
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objectGuid);
			if (metaObjectStub != null)
			{
				if (typeof(ITransitionObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					IObjectProperty property = metaObjectStub.GetProperty(Common.GUID_TRANSITION_DUPLICATION_MODE_PROPERTY);
					ITransitionObjectDuplicationModeProperty val = (ITransitionObjectDuplicationModeProperty)(object)((property is ITransitionObjectDuplicationModeProperty) ? property : null);
					if (val != null && val.Deep)
					{
						return false;
					}
					return true;
				}
				if (typeof(IPropertyObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					Guid[] subObjectGuids = metaObjectStub.SubObjectGuids;
					foreach (Guid guid in subObjectGuids)
					{
						IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guid);
						if (typeof(IPropertyAccessorObject).IsAssignableFrom(metaObjectStub2.ObjectType))
						{
							IObject @object = APEnvironment.ObjectMgr.GetObjectToRead(nProjectHandle, guid).Object;
							IPropertyAccessorObject val2 = (IPropertyAccessorObject)(object)((@object is IPropertyAccessorObject) ? @object : null);
							if (val2 != null && val2.IsGetAccessor)
							{
								return true;
							}
						}
					}
				}
			}
		}
		return false;
	}

	protected static bool ActionFilter(int nProjectHandle, Guid objectGuid)
	{
		if (APEnvironment.ObjectMgr.ExistsObject(nProjectHandle, objectGuid))
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objectGuid);
			if (metaObjectStub != null && typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				IObjectProperty property = metaObjectStub.GetProperty(Common.GUID_ACTION_DUPLICATION_MODE_PROPERTY);
				IActionObjectDuplicationModeProperty val = (IActionObjectDuplicationModeProperty)(object)((property is IActionObjectDuplicationModeProperty) ? property : null);
				if (val != null && val.Deep)
				{
					return false;
				}
				return true;
			}
		}
		return false;
	}
}
