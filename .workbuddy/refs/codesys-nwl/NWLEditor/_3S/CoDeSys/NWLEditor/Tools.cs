#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.MethodObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUImage;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class Tools : IAdapterToolBox
{
	private static readonly int MAX_TOOLBOX_POU_ENTRIES;

	private static Tools _instance;

	private static LList<IToolBoxItem> s_commonToolBoxItems;

	private static LList<IToolBoxItem> s_fbd_ld_ToolBoxItems;

	private static LList<IToolBoxItem> s_ldToolBoxItems;

	private static LList<IToolBoxItem> s_pouToolBoxItems;

	public static Tools Singleton
	{
		get
		{
			if (_instance == null)
			{
				_instance = new Tools();
			}
			return _instance;
		}
	}

	static Tools()
	{
		MAX_TOOLBOX_POU_ENTRIES = 200;
		_instance = null;
		s_commonToolBoxItems = new LList<IToolBoxItem>();
		s_fbd_ld_ToolBoxItems = new LList<IToolBoxItem>();
		s_ldToolBoxItems = new LList<IToolBoxItem>();
		s_pouToolBoxItems = new LList<IToolBoxItem>();
		s_commonToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Network);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.EmptyBox);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.EmptyBoxEnEno);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Assignment);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Jump);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Return);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Input);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Branch);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.And2);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.And3);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Or2);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Or3);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Xor2);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Add2);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Add3);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Sub);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Mul);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Div);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Eq);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ne);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Lt);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Le);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Gt);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ge);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Sel);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Mux);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Limit);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Move);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.ConversionBox);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Rtrig);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ftrig);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Rs);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Sr);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ton);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Tof);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ctu);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Ctd);
		s_fbd_ld_ToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Execute);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDNetwork);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Contact);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.ContactNegated);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.ContactParallel);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.ContactParallelNegated);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.Coil);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.CoilSet);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.CoilReset);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDTon);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDTof);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDCtu);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDCtd);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDMove);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDJump);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDReturn);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDBranch);
		s_ldToolBoxItems.Add((IToolBoxItem)(object)NWLToolBoxItem.LDBranchPoint);
	}

	public IToolBoxItem[] GetToolBoxItems(NWLEditor editor)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Invalid comparison between Unknown and I4
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Invalid comparison between Unknown and I4
		NWLDisplayMode view = editor.View;
		LList<IToolBoxItem> lList = new LList<IToolBoxItem>();
		lList.AddRange(s_commonToolBoxItems);
		if ((int)view != 2)
		{
			lList.AddRange(s_fbd_ld_ToolBoxItems);
		}
		if ((int)view == 0)
		{
			lList.AddRange(s_ldToolBoxItems);
		}
		if ((int)view != 2)
		{
			s_pouToolBoxItems = GetPousToolboxItems(editor.ProjectHandle, editor.ObjectGuid);
			lList.AddRange(s_pouToolBoxItems);
		}
		return lList.ToArray();
	}

	internal static IToolBoxItem ToolBoxItemFromDataObject(IDataObject dataObject)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0074: Expected O, but got Unknown
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c2: Expected O, but got Unknown
		//IL_0178: Unknown result type (might be due to invalid IL or missing references)
		//IL_017f: Expected O, but got Unknown
		if (dataObject != null)
		{
			foreach (IToolBoxItem s_commonToolBoxItem in s_commonToolBoxItems)
			{
				IToolBoxItem val = (IToolBoxItem)dataObject.GetData(((object)s_commonToolBoxItem).GetType());
				if (s_commonToolBoxItem == val)
				{
					return s_commonToolBoxItem;
				}
			}
			foreach (IToolBoxItem s_fbd_ld_ToolBoxItem in s_fbd_ld_ToolBoxItems)
			{
				IToolBoxItem val2 = (IToolBoxItem)dataObject.GetData(((object)s_fbd_ld_ToolBoxItem).GetType());
				if (s_fbd_ld_ToolBoxItem == val2)
				{
					return s_fbd_ld_ToolBoxItem;
				}
			}
			foreach (IToolBoxItem s_ldToolBoxItem in s_ldToolBoxItems)
			{
				IToolBoxItem val3 = (IToolBoxItem)dataObject.GetData(((object)s_ldToolBoxItem).GetType());
				if (s_ldToolBoxItem == val3)
				{
					if (s_ldToolBoxItem == NWLToolBoxItem.LDNetwork)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Network;
					}
					if (s_ldToolBoxItem == NWLToolBoxItem.LDTon)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Ton;
					}
					if (s_ldToolBoxItem == NWLToolBoxItem.LDTof)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Tof;
					}
					if (s_ldToolBoxItem == NWLToolBoxItem.LDJump)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Jump;
					}
					if (s_ldToolBoxItem == NWLToolBoxItem.LDReturn)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Return;
					}
					if (s_ldToolBoxItem == NWLToolBoxItem.LDBranch)
					{
						return (IToolBoxItem)(object)NWLToolBoxItem.Branch;
					}
					return s_ldToolBoxItem;
				}
			}
			foreach (IToolBoxItem s_pouToolBoxItem in s_pouToolBoxItems)
			{
				IToolBoxItem objB = (IToolBoxItem)dataObject.GetData(((object)s_pouToolBoxItem).GetType());
				if (object.Equals(s_pouToolBoxItem, objB))
				{
					return s_pouToolBoxItem;
				}
			}
		}
		return null;
	}

	public LList<IToolBoxItem> GetPousToolboxItems(int nProjectHandle, Guid guidObj)
	{
		//IL_0195: Unknown result type (might be due to invalid IL or missing references)
		//IL_019a: Unknown result type (might be due to invalid IL or missing references)
		//IL_019c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a0: Invalid comparison between Unknown and I4
		//IL_01b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b7: Invalid comparison between Unknown and I4
		//IL_01a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a6: Invalid comparison between Unknown and I4
		//IL_01b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01bd: Invalid comparison between Unknown and I4
		//IL_01a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ac: Invalid comparison between Unknown and I4
		//IL_01bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c3: Invalid comparison between Unknown and I4
		LList<IToolBoxItem> lList = new LList<IToolBoxItem>();
		Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(nProjectHandle);
		Guid guid = Guid.Empty;
		Guid guid2 = guidObj;
		while (guid2 != Guid.Empty)
		{
			if (!((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(nProjectHandle, guid2))
			{
				return lList;
			}
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid2);
			Debug.Assert(metaObjectStub != null);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				guid = guid2;
				break;
			}
			guid2 = metaObjectStub.ParentObjectGuid;
		}
		Guid[] array = allObjects;
		foreach (Guid guid3 in array)
		{
			IMetaObjectStub metaObjectStub2 = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid3);
			if (metaObjectStub2 == null || (!typeof(IPOUObject).IsAssignableFrom(metaObjectStub2.ObjectType) && !typeof(IActionObject).IsAssignableFrom(metaObjectStub2.ObjectType) && !typeof(IPOUMethodObject).IsAssignableFrom(metaObjectStub2.ObjectType)))
			{
				continue;
			}
			if (metaObjectStub2.ObjectGuid == guidObj)
			{
				continue;
			}
			Guid guid4 = Guid.Empty;
			guid2 = metaObjectStub2.ObjectGuid;
			while (guid2 != Guid.Empty)
			{
				IMetaObjectStub metaObjectStub3 = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, guid2);
				Debug.Assert(metaObjectStub3 != null);
				if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub3.ObjectType))
				{
					guid4 = guid2;
					break;
				}
				guid2 = metaObjectStub3.ParentObjectGuid;
			}
			if (guid != guid4)
			{
				continue;
			}
			IPreCompileContext precom;
			ISignature val = Common.FindSignature(metaObjectStub2.ObjectGuid, out precom, bForceLoadLibraries: false);
			string text = string.Empty;
			string text2 = string.Empty;
			if (val != null)
			{
				Operator pOUType = val.POUType;
				if ((int)pOUType <= 87)
				{
					if ((int)pOUType != 60)
					{
						if ((int)pOUType == 87)
						{
							text2 = Strings.NWLFunction;
						}
					}
					else
					{
						if (metaObjectStub2.ParentObjectGuid != guidObj)
						{
							text = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, metaObjectStub2.ParentObjectGuid).Name + "." + metaObjectStub2.Name;
						}
						text2 = Strings.NWLAction;
					}
				}
				else if ((int)pOUType != 88)
				{
					if ((int)pOUType != 93)
					{
						if ((int)pOUType == 118)
						{
							if (metaObjectStub2.ParentObjectGuid != guidObj)
							{
								text = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, metaObjectStub2.ParentObjectGuid).Name + "." + metaObjectStub2.Name;
							}
							text2 = Strings.NWLMethod;
						}
					}
					else
					{
						text2 = Strings.NWLProgram;
					}
				}
				else
				{
					text2 = Strings.NWLFunctionBlock;
				}
			}
			IMetaObject mo = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(nProjectHandle, guid3);
			Debug.Assert(mo != null);
			if (mo.Object is IHiddenObject || APEnvironment.HiddenObjectAdorners.Any((IHiddenObjectAdorner hoa) => hoa.ShouldBeHidden(mo.Object)))
			{
				continue;
			}
			IObjectProperty property = mo.GetProperty(Common.GUID_POUIMAGEPROPERTY);
			IPOUImageProperty val2 = (IPOUImageProperty)(object)((property is IPOUImageProperty) ? property : null);
			Icon icon;
			if (val2 != null && val2.RenderedImage != null)
			{
				icon = Icon.FromHandle(((Bitmap)val2.RenderedImage).GetHicon());
			}
			else
			{
				icon = ((IEngine)APEnvironment.Engine).Frame.GetIconForObject(metaObjectStub2, false);
				if (icon == null)
				{
					icon = Icons.NWLUserPOUSmall;
				}
			}
			if (string.IsNullOrEmpty(text))
			{
				text = metaObjectStub2.Name;
			}
			NWLToolBoxItem item = new NWLToolBoxItem(text2 + " " + text, text, icon, NWLToolBoxCategory.POUs);
			lList.Add((IToolBoxItem)(object)item);
			if (lList.Count >= MAX_TOOLBOX_POU_ENTRIES)
			{
				lList.Clear();
				break;
			}
		}
		return lList;
	}

	public bool MaybeExecuteStandardSpecificCommand(NWLEditor editor, object droppedObject, string stDropPos)
	{
		bool flag = false;
		if (droppedObject == NWLToolBoxItem.EmptyBox)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTEMPTYBOX, "???", "???", "2", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.EmptyBoxEnEno)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTEMPTYENENOBOX, "???", "???", "2", "eneno", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.ConversionBox)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONVERSIONBOX, "BOOL_TO_INT", "???", "1", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.Contact)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACT, "0", "", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.ContactNegated)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACT, "1", "", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.ContactParallel)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACTPARALLEL, "0", "", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.ContactParallelNegated)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTCONTACTPARALLEL, "1", "", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.Branch || droppedObject == NWLToolBoxItem.LDBranch)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTBRANCH, stDropPos);
		}
		else if ((droppedObject as NWLToolBoxItem).Category == NWLToolBoxCategory.POUs)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTBOX, (droppedObject as NWLToolBoxItem).Name, "???", "-1", stDropPos);
		}
		else if (droppedObject == NWLToolBoxItem.LDBranchPoint)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDSETPARALLELBRANCHPOINT, Pos.Down.ToString());
		}
		else if (droppedObject == NWLToolBoxItem.Execute)
		{
			flag |= editor.ExecuteCommand(Common.GUID_COMMANDINSERTEXECUTEBOX, Common.EXECUTEBOX_TYPE, "???", "0", "eneno", stDropPos, "");
		}
		return flag;
	}
}
