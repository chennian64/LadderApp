#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class Common
{
	public static readonly Guid GUID_TOOLBOXVIEWFACTORY = new Guid("{1C243B97-28C7-494b-BF6C-4B158342FA86}");

	public static readonly Guid GUID_EDITUNDO = new Guid("{9ECCAF22-3293-4165-943E-88C2C40B4A58}");

	public static readonly Guid GUID_EDITREDO = new Guid("{871B29A1-9E9F-47f9-A5CE-D56C40976743}");

	public static readonly Guid GUID_EDITCUT = new Guid("{586FB001-60CA-4dd1-A2F9-F9319EE13C95}");

	public static readonly Guid GUID_EDITCOPY = new Guid("{E76B8E0B-9247-41e7-93D5-80FE36AF9449}");

	public static readonly Guid GUID_EDITPASTE = new Guid("{73A7678B-2707-44f6-963B-8A4B3C05A331}");

	public static readonly Guid GUID_EDITDELETE = new Guid("{C5AAECF0-F55A-4864-871E-4584D1CCC9AF}");

	public static readonly Guid GUID_EDITSELECTALL = new Guid("{1C36CA5E-E26D-4edc-9AB7-C7D87690C328}");

	public static readonly Guid GUID_GOTODEFINITIONCOMMAND = new Guid("{D19A9182-FC62-4EA5-BD01-CAD58E092281}");

	public static readonly Guid GUID_PAGEORIENTED_CFCIMPLEMENTATIONOBJECT = new Guid("{30124A67-851D-45EB-873A-0374FA1CFA68}");

	public static readonly Guid GUID_POUIMAGEPROPERTY = new Guid("{BB741845-1EC5-4be9-BB0D-2CF7058AF574}");

	public static readonly Guid GUID_CFCOUTPUTELEMENT = new Guid("{8D9E2B78-3EFE-4fe4-8160-F3A7381DDD8F}");

	public static readonly Guid GUID_CFCBOXELEMENT = new Guid("{F5BECF35-B1F3-4274-B411-81D4B63A1516}");

	public static readonly Guid GUID_CFCJUMPELEMENT = new Guid("{404FA8FC-32E0-49d9-B784-1152D85CE7B3}");

	public static readonly Guid GUID_CFCLABELELEMENT = new Guid("{0ED44292-0B2C-49ee-B8BF-907DDCA2ABD0}");

	public static readonly Guid GUID_CFCRETURNELEMENT = new Guid("{B3224749-F9D1-4135-A0DB-010F406D1105}");

	public static readonly Guid GUID_CFCCOMPOSERELEMENT = new Guid("{A4751422-6E5B-4ae2-A4E0-8FFF1ADC15A8}");

	public static readonly Guid GUID_CFCCOMMENTELEMENT = new Guid("{3487D131-7FD4-48ac-9E99-9E275C3B8FF8}");

	public static readonly Guid GUID_CFCSINKCONNECTIONMARK = new Guid("{9e94943e-4951-4da7-a4e2-1f1bb71a6228}");

	public static readonly Guid GUID_VAR_IN_OUT_PIN = new Guid("{1570565E-4CD5-490e-9211-F9985790D5DB}");

	public static readonly string ST_MINIMAL_NUMBER = "minimal_number";

	public static readonly string ST_DEFAULT_NUMBER = "default_number";

	private static readonly char ATTRIBUTE_PIN_ORDER_SEPERATOR = '*';

	public static readonly IList<Guid> EXECUTIONORDER_ELEMENT_GUIDS = new List<Guid> { GUID_CFCBOXELEMENT, GUID_CFCCOMPOSERELEMENT, GUID_CFCOUTPUTELEMENT, GUID_CFCJUMPELEMENT, GUID_CFCLABELELEMENT, GUID_CFCRETURNELEMENT };

	public static readonly Pen PEN_MONITORING_BOOL_TRUE = new Pen(Color.Blue, 3f);

	public static readonly Pen PEN_MONITORING_BOOL_FALSE = new Pen(Color.Black, 3f);

	public static readonly Pen PEN_SELECTEDCONNECTION = new Pen(Color.Red);

	public static readonly Pen PEN_DEFAULT = new Pen(Color.Black);

	public static readonly int SHADOW_DISTANCE = 1;

	public static readonly Color SHADOW_COLOR = ControlPaint.LightLight(Color.Gray);

	public static readonly Color SHADOW_COLLISION_COLOR = ControlPaint.LightLight(Color.Red);

	public static readonly int SHADOW_WIDTH = 3;

	public static readonly Version V3_4_1_0 = new Version(3, 4, 1, 0);

	private static ILanguageModelBuilder4 s_lmBuilder = null;

	public static CFCEditor FocusedCFCEditor => UIHelper.GetFirstFocusedUiElement<CFCEditor>();

	public static bool IsEditingCFCObject
	{
		get
		{
			IEditorView editorViewInFront = ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront;
			if (editorViewInFront != null && ((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(editorViewInFront.Editor.ProjectHandle, editorViewInFront.Editor.ObjectGuid))
			{
				IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(editorViewInFront.Editor.ProjectHandle, editorViewInFront.Editor.ObjectGuid);
				Debug.Assert(metaObjectStub != null);
				Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
				if (embeddedObjectTypes != null)
				{
					Type[] array = embeddedObjectTypes;
					foreach (Type c in array)
					{
						if (typeof(ICFCImplementationObject).IsAssignableFrom(c))
						{
							return true;
						}
					}
				}
			}
			return false;
		}
	}

	public static ICFCImplementationObject EditedCFCObject
	{
		get
		{
			//IL_0060: Unknown result type (might be due to invalid IL or missing references)
			//IL_0066: Expected O, but got Unknown
			IEditorView editorViewInFront = ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront;
			if (editorViewInFront != null)
			{
				IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(editorViewInFront.Editor.ProjectHandle, editorViewInFront.Editor.ObjectGuid);
				Debug.Assert(objectToRead != null);
				IEmbeddedObject[] embeddedObjects = objectToRead.Object.EmbeddedObjects;
				if (embeddedObjects != null)
				{
					IEmbeddedObject[] array = embeddedObjects;
					foreach (IEmbeddedObject val in array)
					{
						if (val is ICFCImplementationObject)
						{
							return (ICFCImplementationObject)val;
						}
					}
				}
			}
			return null;
		}
	}

	internal static bool IsAskedForAdvancedRouting { get; set; }

	public static ILanguageModelBuilder4 LMBuilder
	{
		get
		{
			if (s_lmBuilder == null)
			{
				ILanguageModelBuilder obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateLanguageModelBuilder();
				s_lmBuilder = (ILanguageModelBuilder4)(object)((obj is ILanguageModelBuilder4) ? obj : null);
			}
			return s_lmBuilder;
		}
	}

	internal static Pen GetPenForConnection(ICFCMonitoringConnection connection)
	{
		//IL_0113: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		Pen result = null;
		bool result2;
		if (connection.OnlineVarRef != null)
		{
			connection.OnlineVarRef.ResumeMonitoring();
			if (connection.OnlineVarRef is IOnlineVarRef5 && ((IOnlineVarRef5)/*isinst with value type is only supported in some contexts*/).FlowControl && !((IOnlineVarRef5)/*isinst with value type is only supported in some contexts*/).Reached)
			{
				result = new Pen(Color.Gray);
			}
			else if (connection.OnlineVarRef is IOnlineVarRef5 && ((IOnlineVarRef5)/*isinst with value type is only supported in some contexts*/).FlowControl && ((IOnlineVarRef5)/*isinst with value type is only supported in some contexts*/).Reached && (int)connection.OnlineVarRef.State == 0)
			{
				result = ((!bool.TryParse(connection.OnlineVarRef.Value.ToString(), out result2)) ? new Pen(Color.Black) : (result2 ? PEN_MONITORING_BOOL_TRUE : PEN_MONITORING_BOOL_FALSE));
			}
			else if ((int)connection.TypeClass == 0 && (int)connection.OnlineVarRef.State == 0 && bool.TryParse(connection.OnlineVarRef.Value.ToString(), out result2))
			{
				result = (result2 ? PEN_MONITORING_BOOL_TRUE : PEN_MONITORING_BOOL_FALSE);
			}
		}
		else if ((int)connection.TypeClass == 0 && connection.Value != null && bool.TryParse(connection.Value.ToString(), out result2))
		{
			result = (result2 ? PEN_MONITORING_BOOL_TRUE : PEN_MONITORING_BOOL_FALSE);
		}
		return result;
	}

	internal static void SetPinPen(GfxEdAdapter adapter, ICFCConnection connection, Pen pen)
	{
		if (connection != null)
		{
			if (adapter.GetCellForItem(connection.SourcePinId) is CFCPinCell cFCPinCell)
			{
				cFCPinCell.Pen = pen;
			}
			if (adapter.GetCellForItem(connection.DestinationPinId) is CFCPinCell cFCPinCell2)
			{
				cFCPinCell2.Pen = pen;
			}
		}
	}

	internal static IList<ICFCConnection> GetAssociatedConnections(ICFCImplementationObject implObj, ICFCPin pin)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Expected O, but got Unknown
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		foreach (ICFCItem item in (IEnumerable)implObj.Items)
		{
			object obj = (object)item;
			ICFCConnection val = (ICFCConnection)((obj is ICFCConnection) ? obj : null);
			if (val != null && (val.SourcePin == pin || val.DestinationPin == pin) && val.SourcePin != null && val.DestinationPin != null)
			{
				lList.Add(val);
			}
		}
		return lList;
	}

	private static void LoadConnectionsFromImplementationObject(ICFCImplementationObject implObj, ICFCPin pin, LList<ICFCConnection> list)
	{
		foreach (ICFCConnection item in ((IEnumerable)implObj.Items).OfType<ICFCConnection>())
		{
			ICFCConnection val = ((item is ICFCConnection) ? item : null);
			if (val != null && (val.SourcePin == pin || val.DestinationPin == pin))
			{
				list.Add(val);
			}
		}
	}

	internal static ICFCItem4 GetConnectedInputItem(ICFCImplementationObject implObj, ICFCElement element, int index)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		ICFCItem4 result = null;
		if (index < element.Inputs.Count)
		{
			ICFCItem obj = element.Inputs[index];
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (val != null)
			{
				IList<ICFCConnection> associatedConnections = GetAssociatedConnections(implObj, val);
				if (associatedConnections != null && associatedConnections.Count == 1)
				{
					result = (ICFCItem4)((associatedConnections[0].SourcePin == null) ? /*isinst with value type is only supported in some contexts*/: /*isinst with value type is only supported in some contexts*/);
				}
			}
		}
		return result;
	}

	private static void MakeNetwork(ICFCItem item, int nNetworkNumber, LDictionary<long, int> itemIdToNetworkNumber, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
	{
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Expected O, but got Unknown
		Debug.Assert(item != null);
		Debug.Assert(itemIdToNetworkNumber != null);
		itemIdToNetworkNumber[item.Id] = nNetworkNumber;
		if (!(item is ICFCElement))
		{
			return;
		}
		ICFCElement val = (ICFCElement)item;
		for (int i = 0; i < val.Inputs.Count; i++)
		{
			ICFCElement elementConnectedAtInput = GetElementConnectedAtInput(val, i, inputPinIdsToOutputPinIds, implObj);
			if (elementConnectedAtInput != null && itemIdToNetworkNumber[((ICFCItem)elementConnectedAtInput).Id] < 0)
			{
				MakeNetwork((ICFCItem)(object)elementConnectedAtInput, nNetworkNumber, itemIdToNetworkNumber, inputPinIdsToOutputPinIds, implObj);
			}
		}
		for (int j = 0; j < val.Outputs.Count; j++)
		{
			foreach (ICFCElement item2 in GetElementsConnectedAtOutput(val, j, inputPinIdsToOutputPinIds, implObj))
			{
				if (itemIdToNetworkNumber[((ICFCItem)item2).Id] < 0)
				{
					MakeNetwork((ICFCItem)(object)item2, nNetworkNumber, itemIdToNetworkNumber, inputPinIdsToOutputPinIds, implObj);
				}
			}
		}
	}

	private static ICFCElement GetElementConnectedAtInput(ICFCElement element, int nInput, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
	{
		Debug.Assert(element != null);
		Debug.Assert(nInput >= 0);
		Debug.Assert(nInput < element.Inputs.Count);
		Debug.Assert(inputPinIdsToOutputPinIds != null);
		Debug.Assert(implObj != null);
		ICFCItem obj = element.Inputs[nInput];
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		if (val == null)
		{
			return null;
		}
		if (!inputPinIdsToOutputPinIds.TryGetValue(((ICFCItem)val).Id, out var value))
		{
			return null;
		}
		ICFCItem obj2 = implObj.Find(value);
		ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
		if (val2 == null || ((ICFCItem)val2).OwningList == null)
		{
			return null;
		}
		object owner = ((ICFCItem)val2).OwningList.Owner;
		return (ICFCElement)((owner is ICFCElement) ? owner : null);
	}

	private static IEnumerable<ICFCElement> GetElementsConnectedAtOutput(ICFCElement element, int nOutput, LDictionary<long, long> inputPinIdsToOutputPinIds, ICFCImplementationObject implObj)
	{
		//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c7: Expected O, but got Unknown
		Debug.Assert(element != null);
		Debug.Assert(nOutput >= 0);
		Debug.Assert(nOutput < element.Outputs.Count);
		Debug.Assert(inputPinIdsToOutputPinIds != null);
		Debug.Assert(implObj != null);
		LList<ICFCElement> lList = new LList<ICFCElement>();
		ICFCItem obj = element.Outputs[nOutput];
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		if (val != null)
		{
			foreach (KeyValuePair<long, long> inputPinIdsToOutputPinId in inputPinIdsToOutputPinIds)
			{
				long key = inputPinIdsToOutputPinId.Key;
				if (inputPinIdsToOutputPinId.Value == ((ICFCItem)val).Id)
				{
					ICFCItem obj2 = implObj.Find(key);
					ICFCPin val2 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
					if (val2 != null && ((ICFCItem)val2).OwningList != null && ((ICFCItem)val2).OwningList.Owner is ICFCElement)
					{
						lList.Add((ICFCElement)((ICFCItem)val2).OwningList.Owner);
					}
				}
			}
		}
		return lList;
	}

	internal static IEnumerable<IEnumerable<ICFCItem>> SeperateNetworks(ICFCImplementationObject impl)
	{
		LDictionary<long, long> lDictionary = new LDictionary<long, long>();
		foreach (ICFCItem item in (IEnumerable)impl.Items)
		{
			ICFCItem val = item;
			if (val is ICFCConnection)
			{
				ICFCPin sourcePin = ((ICFCConnection)val).SourcePin;
				ICFCPin destinationPin = ((ICFCConnection)val).DestinationPin;
				if (sourcePin != null && destinationPin != null)
				{
					lDictionary[((ICFCItem)destinationPin).Id] = ((ICFCItem)sourcePin).Id;
				}
			}
		}
		LDictionary<long, int> lDictionary2 = new LDictionary<long, int>();
		int num = 0;
		foreach (ICFCItem item2 in (IEnumerable)impl.Items)
		{
			ICFCItem val2 = item2;
			if (!(val2 is ICFCPage))
			{
				lDictionary2[val2.Id] = -1;
			}
		}
		foreach (ICFCItem item3 in (IEnumerable)impl.Items)
		{
			ICFCItem val3 = item3;
			if (!(val3 is ICFCPage) && lDictionary2[val3.Id] < 0)
			{
				MakeNetwork(val3, num, lDictionary2, lDictionary, impl);
				num++;
			}
		}
		LList<ICFCItem>[] array = new LList<ICFCItem>[num];
		foreach (KeyValuePair<long, int> item4 in lDictionary2)
		{
			if (array[item4.Value] == null)
			{
				array[item4.Value] = new LList<ICFCItem>();
			}
			ICFCItem val4 = impl.Find(item4.Key);
			if (!(val4 is ICFCConnection) && !(val4 is ICFCPage))
			{
				array[item4.Value].Add(val4);
			}
		}
		foreach (LList<ICFCItem> item5 in array.Where((LList<ICFCItem> p) => p.Count > 0))
		{
			yield return item5;
		}
	}

	internal static TypeClass? GetTypeClass(IHost host, IPreCompileContext pcc, ICFCConnection connection, string stPOU)
	{
		//IL_0119: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f6: Unknown result type (might be due to invalid IL or missing references)
		TypeClass? result = null;
		string expression = ((ICFCItem)connection).GetExpression(0);
		if (expression == null || expression.Contains("???"))
		{
			return (TypeClass)29;
		}
		IIdentifierInfo[] identifierInfo = pcc.GetIdentifierInfo(host.ObjectGuid, expression);
		if (identifierInfo == null || (identifierInfo != null && (identifierInfo.Length == 0 || identifierInfo[0].Type == null)))
		{
			ICFCPin val = (ICFCPin)((connection.SourcePin == null) ? ((object)/*isinst with value type is only supported in some contexts*/) : ((object)connection.SourcePin));
			try
			{
				if (val != null)
				{
					ICFCItem5 val2 = (ICFCItem5)((val != null && ((ICFCItem)val).OwningList != null) ? /*isinst with value type is only supported in some contexts*/: null);
					if (val2 != null && !string.IsNullOrEmpty(val2.FullStatementsNotImplicit))
					{
						LStringBuilder lStringBuilder = new LStringBuilder(" dummyCFCLazyInference := ");
						lStringBuilder.AppendLine(val2.FullStatementsNotImplicit);
						IDeclarationInfo[] array = pcc.ParseForUnknownIdentifiers(lStringBuilder.ToString(), stPOU, string.Empty);
						if (array != null && array.Length != 0)
						{
							return array[array.Length - 1].DerivedType.Class;
						}
					}
				}
			}
			catch (Exception)
			{
				result = (TypeClass)29;
			}
		}
		else
		{
			result = identifierInfo[0].Type.Class;
		}
		return result;
	}

	internal static IList<ICFCConnection> GetAssociatedConnections(ICFCImplementationObject implObj, ICFCElement element)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		((IEnumerable)implObj.Items).OfType<ICFCConnection>().ToArray();
		foreach (ICFCConnection item in ((IEnumerable)implObj.Items).OfType<ICFCConnection>())
		{
			ICFCConnection val = ((item is ICFCConnection) ? item : null);
			if (val != null && ((val.SourcePin != null && ((ICFCItem)val.SourcePin).OwningList == element.Outputs) || (val.SourcePin != null && ((ICFCItem)val.SourcePin).OwningList == element.Inputs) || (val.DestinationPin != null && ((ICFCItem)val.DestinationPin).OwningList == element.Outputs) || (val.DestinationPin != null && ((ICFCItem)val.DestinationPin).OwningList == element.Inputs)))
			{
				lList.Add(val);
			}
		}
		return lList;
	}

	public static void DrawLineMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		g.DrawLine(pen, rect.Left, rect.Bottom - 3, rect.Right, rect.Bottom - 3);
		g.DrawLine(pen, rect.Left, rect.Bottom - 1, rect.Right, rect.Bottom - 1);
	}

	public static void DrawWavyMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		int num = rect.Bottom - 2;
		for (int i = rect.Left; i < rect.Right; i += 4)
		{
			g.DrawLine(pen, i, num, i + 1, num - 1);
			g.DrawLine(pen, i + 1, num - 1, i + 3, num + 1);
		}
	}

	public static bool IsConnected(ICFCImplementationObject implObj, ICFCPin pin)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected O, but got Unknown
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		if (pin == null)
		{
			throw new ArgumentNullException("pin");
		}
		foreach (ICFCItem item in (IEnumerable)implObj.Items)
		{
			object obj = (object)item;
			ICFCConnection val = (ICFCConnection)((obj is ICFCConnection) ? obj : null);
			if (val != null && (val.SourcePinId == ((ICFCItem)pin).Id || val.DestinationPinId == ((ICFCItem)pin).Id))
			{
				return true;
			}
		}
		return false;
	}

	public static bool IsHidden(IVariable variable)
	{
		if (variable == null)
		{
			return true;
		}
		return variable.HasAttribute(CompileAttributes.ATTRIBUTE_HIDE);
	}

	public static Icon GetIcon(IIdentifierInfo iii)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		if (iii == null)
		{
			throw new ArgumentNullException("iii");
		}
		if ((iii.Flags & 1) != 0)
		{
			return GetIcon(iii.Variable);
		}
		if ((iii.Flags & 2) != 0)
		{
			return GetIcon(iii.Signature);
		}
		return null;
	}

	private static Icon GetIcon(ISignature signature)
	{
		if (signature == null)
		{
			return null;
		}
		IPreCompileContext val = default(IPreCompileContext);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(signature.ObjectGuid, ref val);
		if (val == null)
		{
			return null;
		}
		int num = -1;
		string libraryPath = val.LibraryPath;
		if (libraryPath == null || libraryPath.Length == 0)
		{
			num = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		}
		else
		{
			IProject[] projects = ((IEngine)APEnvironment.Engine).Projects.Projects;
			Debug.Assert(projects != null);
			IProject[] array = projects;
			foreach (IProject val2 in array)
			{
				if (string.Compare(val2.Id, libraryPath, StringComparison.OrdinalIgnoreCase) == 0)
				{
					num = val2.Handle;
					break;
				}
			}
		}
		try
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(num, signature.ObjectGuid);
			Debug.Assert(metaObjectStub != null);
			Icon iconForObject = ((IEngine)APEnvironment.Engine).Frame.GetIconForObject(metaObjectStub, false);
			if (iconForObject == null)
			{
				iconForObject = ((IEngine)APEnvironment.Engine).Frame.GetIconForObject(metaObjectStub, true);
			}
			return iconForObject;
		}
		catch
		{
			return null;
		}
	}

	private static Icon GetIcon(IVariable variable)
	{
		if (variable == null)
		{
			return null;
		}
		if (variable.GetFlag((VarFlag)2))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarInputSmall.ico");
		}
		if (variable.GetFlag((VarFlag)4))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarOutputSmall.ico");
		}
		if (variable.GetFlag((VarFlag)8))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarInOutSmall.ico");
		}
		if (variable.GetFlag((VarFlag)134217728))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarStatSmall.ico");
		}
		if (variable.GetFlag((VarFlag)2097152))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarTempSmall.ico");
		}
		if (variable.GetFlag((VarFlag)128))
		{
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.EnumSmall.ico");
		}
		if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_TRANSITION))
			{
				return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.TransitionSmall.ico");
			}
			return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.PropertySmall.ico");
		}
		return ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.CFCEditor.Resources.VarSmall.ico");
	}

	internal static IEnumerable<ISignature2> FindSignaturesByName(int nProjectHandle, Guid callingObjectGuid, string stName, bool bForceLoadLibraries)
	{
		IEnumerable<ISignature2> enumerable = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, stName).OfType<ISignature2>();
		CFCEditor focusedCFCEditor = FocusedCFCEditor;
		if ((enumerable == null || !enumerable.Any()) && focusedCFCEditor != null && focusedCFCEditor.IsExcludedFromBuild)
		{
			enumerable = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, Guid.Empty, callingObjectGuid, stName).OfType<ISignature2>();
		}
		int num = stName.LastIndexOf('.');
		if ((enumerable == null || !enumerable.Any()) && num > 0)
		{
			try
			{
				string oldValue = stName.Substring(0, num);
				string empty = string.Empty;
				string typePrefix = GetTypePrefix(stName, callingObjectGuid);
				if (!string.IsNullOrEmpty(typePrefix))
				{
					empty = stName.Replace(oldValue, typePrefix);
					enumerable = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, empty).OfType<ISignature2>();
				}
			}
			catch
			{
			}
		}
		if ((enumerable == null || !enumerable.Any()) && bForceLoadLibraries)
		{
			ForceLoad();
			enumerable = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, Guid.Empty, callingObjectGuid, stName).OfType<ISignature2>();
		}
		return enumerable;
	}

	internal static string GetTypePrefix(string stTypeString, Guid callingObjectGuid)
	{
		int num = stTypeString.LastIndexOf('.');
		if (num > 0)
		{
			string text = stTypeString.Substring(0, num);
			IPreCompileContext val = default(IPreCompileContext);
			((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(callingObjectGuid, ref val);
			if (val != null)
			{
				IIdentifierInfo[] identifierInfo = val.GetIdentifierInfo(callingObjectGuid, text);
				if (identifierInfo != null && identifierInfo.Length != 0)
				{
					IIdentifierInfo val2 = identifierInfo[0];
					if (val2 != null && val2.Type != null)
					{
						return ((object)val2.Type).ToString();
					}
				}
			}
		}
		return string.Empty;
	}

	internal static bool CanPrepareBoxForForce(GfxEdAdapter adapter)
	{
		if (adapter == null)
		{
			return false;
		}
		if (adapter.SelectedItems.Length == 0)
		{
			return false;
		}
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0))
		{
			long[] selectedItems = adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem obj = adapter.Host.ImplementationObject.Find(num);
				ICFCElement6 val = (ICFCElement6)(object)((obj is ICFCElement6) ? obj : null);
				if (val != null)
				{
					if (!val.CanForceValue)
					{
						return false;
					}
					continue;
				}
				return false;
			}
			return true;
		}
		return false;
	}

	internal static bool CanForceValue(GfxEdAdapter adapter)
	{
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0070: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b4: Invalid comparison between Unknown and I4
		if (adapter == null)
		{
			return false;
		}
		if (adapter.SelectedItems.Length == 1 && !string.IsNullOrEmpty(adapter.Host.OnlineState.InstancePath) && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0))
		{
			long[] selectedItems = adapter.SelectedItems;
			foreach (long num in selectedItems)
			{
				ICFCItem val = adapter.Host.ImplementationObject.Find(num);
				if (!(val is ICFCPin))
				{
					continue;
				}
				if ((int)((ICFCPin)((val is ICFCPin) ? val : null)).Direction == 0)
				{
					ICFCItemList owningList = val.OwningList;
					object obj = ((owningList != null) ? owningList.Owner : null);
					ICFCElement6 val2 = (ICFCElement6)((obj is ICFCElement6) ? obj : null);
					if (val2 != null && TypeGuidAttribute.FromObject((object)val2).Guid == APEnvironment.CFCBoxElementTypeGuid && (int)((ICFCElement)val2).KindOfCall == 3 && val2.Forced)
					{
						return true;
					}
				}
				return false;
			}
		}
		return false;
	}

	internal static ISignature2 FindSignature(Guid guidObject, out IPreCompileContext precom, bool bForceLoadLibraries)
	{
		ISignature obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
		ISignature2 val = (ISignature2)(object)((obj is ISignature2) ? obj : null);
		if (val == null && bForceLoadLibraries)
		{
			ForceLoad();
			ISignature obj2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
			val = (ISignature2)(object)((obj2 is ISignature2) ? obj2 : null);
		}
		return val;
	}

	internal static IVariable2[] LMM4_GetAllVariables(ISignature2 sign, bool bForceLoadLibraries)
	{
		IVariable2[] allVariables = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables(sign);
		if ((allVariables == null || allVariables.Length == 0) && bForceLoadLibraries)
		{
			ForceLoad();
			allVariables = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables(sign);
		}
		string[] array = new string[2]
		{
			CFCEditorAttributeProvider.ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS.Name,
			CFCEditorAttributeProvider.ATTRIBUTE_PIN_PRESENTATION_ORDER_OUTPUTS.Name
		};
		if (allVariables != null)
		{
			LList<IVariable2> lList = new LList<IVariable2>(allVariables.Length);
			IEnumerable<IVariable2> enumerable = allVariables.Where((IVariable2 p) => ((IVariable)p).GetFlag((VarFlag)2) || ((IVariable)p).GetFlag((VarFlag)8));
			IEnumerable<IVariable2> enumerable2 = allVariables.Where((IVariable2 p) => ((IVariable)p).GetFlag((VarFlag)4));
			string[] array2 = array;
			foreach (string text in array2)
			{
				IEnumerable<IVariable2> enumerable3 = ((text == CFCEditorAttributeProvider.ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS.Name) ? enumerable : enumerable2);
				if (GetPinOrderFromAttribute((ISignature)(object)sign, text, out var orderedNames))
				{
					foreach (string variableName in orderedNames)
					{
						if (variableName == ATTRIBUTE_PIN_ORDER_SEPERATOR.ToString())
						{
							InsertUndefinedVariables(lList, enumerable3, orderedNames);
							continue;
						}
						IVariable2 val = enumerable3.FirstOrDefault((IVariable2 p) => ((IVariable)p).OrgName.Equals(variableName, StringComparison.InvariantCultureIgnoreCase));
						if (val != null)
						{
							lList.Add(val);
						}
					}
					if (orderedNames.IndexOf(ATTRIBUTE_PIN_ORDER_SEPERATOR.ToString()) < 0)
					{
						InsertUndefinedVariables(lList, enumerable3, orderedNames);
					}
				}
				else
				{
					lList.AddRange(enumerable3);
				}
			}
			return lList.ToArray();
		}
		return allVariables;
	}

	private static void InsertUndefinedVariables(LList<IVariable2> orderedResult, IEnumerable<IVariable2> allVariables, IList<string> orderedNames)
	{
		orderedResult.AddRange(allVariables.Where((IVariable2 p) => !orderedNames.Any((string q) => q.Equals(((IVariable)p).OrgName, StringComparison.InvariantCultureIgnoreCase))));
	}

	internal static bool GetPinOrderFromAttribute(ISignature sign, string stAttributeName, out IList<string> orderedNames)
	{
		orderedNames = new LList<string>();
		if (sign == null || !sign.HasAttribute(stAttributeName))
		{
			return false;
		}
		string attributeValue = sign.GetAttributeValue(stAttributeName);
		try
		{
			string[] array = attributeValue.Split(',');
			foreach (string text in array)
			{
				orderedNames.Add(text.Trim());
			}
		}
		catch
		{
			return false;
		}
		return true;
	}

	private static void ForceLoad()
	{
		((IObjectManager)APEnvironment.ObjectMgr).FinishLoadProject(((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle);
		((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ProcessQueuedLibraryPreCompileContexts(true);
	}

	internal static Operator GetOperator(string stString)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Invalid comparison between Unknown and I4
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Invalid comparison between Unknown and I4
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Invalid comparison between Unknown and I4
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Invalid comparison between Unknown and I4
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Invalid comparison between Unknown and I4
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Invalid comparison between Unknown and I4
		//IL_005c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Invalid comparison between Unknown and I4
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0085: Invalid comparison between Unknown and I4
		//IL_00a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Invalid comparison between Unknown and I4
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Invalid comparison between Unknown and I4
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(stString, false, false, false, false);
		IToken val2 = null;
		IToken val3 = null;
		IToken val4 = default(IToken);
		val.GetNext(ref val4);
		if ((int)val4.Type != 21)
		{
			val.GetNext(ref val2);
			if ((int)val2.Type != 21)
			{
				val.GetNext(ref val3);
			}
		}
		if (((int)val4.Type != 15 || (int)val.GetOperator(val4) == 121 || val2 == null || (int)val2.Type != 21) && ((int)val4.Type != 15 || (int)val.GetOperator(val4) != 121 || val2 == null || (int)val2.Type != 15 || (int)val.GetOperator(val2) != 183 || val3 == null || (int)val3.Type != 21))
		{
			return (Operator)0;
		}
		return val.GetOperator(val4);
	}

	public static string GetVariableToDeclare(string stDeclarationText, out IType type)
	{
		type = null;
		string text = stDeclarationText.Trim();
		if (!text.EndsWith(";"))
		{
			text += ";";
		}
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
		IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
		IParser3 val2 = (IParser3)(object)((obj is IParser3) ? obj : null);
		if (val2 != null)
		{
			IStatement obj2 = val2.ParseVariableDeclarationList();
			ISequenceStatement val3 = (ISequenceStatement)(object)((obj2 is ISequenceStatement) ? obj2 : null);
			if (val3 != null && val3.Statements.Length == 1)
			{
				IStatement obj3 = val3.Statements[0];
				IVariableDeclarationStatement val4 = (IVariableDeclarationStatement)(object)((obj3 is IVariableDeclarationStatement) ? obj3 : null);
				if (val4 != null)
				{
					type = val4.DeclaredType;
					IExpression[] variableNames = val4.VariableNames;
					if (variableNames != null && variableNames.Length == 1)
					{
						IExpression obj4 = variableNames[0];
						IVariableExpression val5 = (IVariableExpression)(object)((obj4 is IVariableExpression) ? obj4 : null);
						if (val5 != null)
						{
							return val5.Name;
						}
					}
				}
			}
		}
		return string.Empty;
	}

	internal static ICFCPin GetFreeInput(ICFCImplementationObject implObj, ICFCElement element)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		Debug.Assert(implObj != null);
		Debug.Assert(element != null);
		foreach (ICFCPin item in (IEnumerable)element.Inputs)
		{
			ICFCPin val = item;
			IList<ICFCConnection> associatedConnections = GetAssociatedConnections(implObj, val);
			if (associatedConnections == null || associatedConnections.Count == 0)
			{
				return val;
			}
		}
		return null;
	}

	internal static ICFCPin GetFreeOutput(ICFCImplementationObject implObj, ICFCElement element)
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		Debug.Assert(implObj != null);
		Debug.Assert(element != null);
		foreach (ICFCPin item in (IEnumerable)element.Outputs)
		{
			ICFCPin val = item;
			IList<ICFCConnection> associatedConnections = GetAssociatedConnections(implObj, val);
			if (associatedConnections == null || associatedConnections.Count == 0)
			{
				return val;
			}
		}
		return null;
	}

	internal static ICFCText GetTextForPin(ICFCPin pin)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Expected O, but got Unknown
		//IL_00e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ea: Expected O, but got Unknown
		ICFCElement val = (ICFCElement)((((ICFCItem)pin).OwningList != null) ? ((ICFCItem)pin).OwningList.Owner : null);
		if (val == null)
		{
			return null;
		}
		Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
		if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid)
		{
			ICFCText result = null;
			if (val.Inputs.IndexOf((ICFCItem)(object)pin) >= 0)
			{
				ICFCItem obj = val.Texts[val.Inputs.IndexOf((ICFCItem)(object)pin)];
				result = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			}
			else if (val.Outputs.IndexOf((ICFCItem)(object)pin) >= 0)
			{
				ICFCItem obj2 = val.Texts[val.Inputs.Count + val.Outputs.IndexOf((ICFCItem)(object)pin)];
				result = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			}
			return result;
		}
		if (guid == APEnvironment.CFCInputElementTypeGuid || guid == APEnvironment.CFCOutputElementTypeGuid)
		{
			return (ICFCText)val.Texts[0];
		}
		return null;
	}

	internal static ItemInfo GetItemInfoForPin(IPreCompileContext pcc, ICFCPin pin, Guid objectGuid, int projectHandle)
	{
		ICFCText textForPin = GetTextForPin(pin);
		if (textForPin != null)
		{
			return GetItemInfoForText(pcc, textForPin, objectGuid, projectHandle);
		}
		return null;
	}

	internal static bool CheckUserForAdvancedRoutingExplicit()
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		APEnvironment.MessageService.Prompt(Strings.ExplicitAdvancedRoutingInfoText, (PromptChoice)0, (PromptResult)0, "CFCEditorShowExplicitAdvancedRoutingText", (object[])null);
		OptionsHelper.AdviseAdvancedRouting = false;
		return true;
	}

	internal static ItemInfo GetItemInfoForText(IPreCompileContext pcc, ICFCText text, Guid objectGuid, int projectHandle)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Expected O, but got Unknown
		//IL_0189: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b8: Expected O, but got Unknown
		ICFCElement val = (ICFCElement)((((ICFCItem)text).OwningList != null && ((ICFCItem)text).OwningList.Owner is ICFCElement) ? ((ICFCItem)text).OwningList.Owner : null);
		if (val == null)
		{
			return null;
		}
		Guid guid = TypeGuidAttribute.FromObject((object)val).Guid;
		if (guid == APEnvironment.CFCBoxElementTypeGuid || guid == APEnvironment.CFCSelectorElementTypeGuid || guid == APEnvironment.CFCComposerElementTypeGuid)
		{
			ICFCText val2 = null;
			if (guid == APEnvironment.CFCBoxElementTypeGuid)
			{
				ICFCItem obj = val.Texts[val.Inputs.Count + val.Outputs.Count];
				val2 = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			}
			else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
			{
				ICFCItem obj2 = val.Texts[0];
				val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			}
			else if (guid == APEnvironment.CFCComposerElementTypeGuid)
			{
				ICFCItem obj3 = val.Texts[val.Inputs.Count];
				val2 = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
			}
			string text2 = ((val2 != null) ? val2.Text : null);
			ICFCText val3 = null;
			if (guid == APEnvironment.CFCBoxElementTypeGuid && val.Inputs.Count + val.Outputs.Count + 1 < val.Texts.Count)
			{
				ICFCItem obj4 = val.Texts[val.Inputs.Count + val.Outputs.Count + 1];
				val3 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
			}
			string text3 = ((val3 != null) ? val3.Text : null);
			string text4 = null;
			if (text != val2 && text != val3)
			{
				text4 = text.Text;
			}
			if (text4 != null)
			{
				ISignature val4 = FindSignatureByTypeText(projectHandle, objectGuid, text2, val.KindOfCall);
				if (val4 == null)
				{
					return null;
				}
				IVariable val5 = null;
				if (val4 is ISignature2)
				{
					IVariable2[] allVariables = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables((ISignature2)val4);
					foreach (IVariable2 val6 in allVariables)
					{
						if (string.Equals(text4, ((IVariable)val6).OrgName, StringComparison.OrdinalIgnoreCase))
						{
							val5 = (IVariable)(object)val6;
							break;
						}
					}
				}
				else
				{
					IVariable[] all = val4.All;
					foreach (IVariable val7 in all)
					{
						if (string.Equals(text4, val7.OrgName, StringComparison.OrdinalIgnoreCase))
						{
							val5 = val7;
							break;
						}
					}
				}
				if (val5 == null)
				{
					return null;
				}
				IIdentifierInfo[] identifierInfo = pcc.GetIdentifierInfo(objectGuid, ((object)val5.Type).ToString());
				if (identifierInfo != null && identifierInfo.Count() > 0 && !string.IsNullOrEmpty(val4.LibraryPath) && identifierInfo[0].Signature != null && val4.ObjectGuid != identifierInfo[0].Signature.ObjectGuid)
				{
					return null;
				}
				string localInstancePath = ((text3 != null) ? $"{text3}.{text4}" : ((text2 == null) ? null : $"{text2}.{text4}"));
				return GetItemInfo(pcc, val4, val5, localInstancePath);
			}
			if (text3 != null)
			{
				ISignature signature;
				IVariable val8 = FindVariableByExpressionText(pcc, text3, objectGuid, out signature);
				if (val8 == null)
				{
					return null;
				}
				return GetItemInfo(pcc, signature, val8, text3);
			}
			if (text2 != null)
			{
				ISignature val9 = FindSignatureByTypeText(projectHandle, objectGuid, text2, val.KindOfCall);
				if (val9 == null)
				{
					return null;
				}
				return GetItemInfo(pcc, val9, null, text2);
			}
			return null;
		}
		if (guid == APEnvironment.CFCInputElementTypeGuid || guid == APEnvironment.CFCOutputElementTypeGuid)
		{
			ISignature signature2;
			IVariable val10 = FindVariableByExpressionText(pcc, text.Text, objectGuid, out signature2);
			if (val10 == null)
			{
				return null;
			}
			return GetItemInfo(pcc, signature2, val10, text.Text);
		}
		return null;
	}

	internal static string GetParamsBaseType(string stTypeCandidate)
	{
		string text = stTypeCandidate;
		try
		{
			if (text.StartsWith("PARAMS", StringComparison.InvariantCultureIgnoreCase) && text.LastIndexOf(")") > 0)
			{
				text = ((text.LastIndexOf(")") + 5 > text.Length) ? stTypeCandidate : text.Substring(text.LastIndexOf(")") + 5));
			}
		}
		catch (Exception)
		{
			text = stTypeCandidate;
		}
		return text;
	}

	private static ItemInfo GetItemInfo(IPreCompileContext pcc, ISignature signature, IVariable variable, string localInstancePath)
	{
		//IL_01a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ad: Expected O, but got Unknown
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Invalid comparison between Unknown and I4
		//IL_00a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a9: Invalid comparison between Unknown and I4
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c6: Invalid comparison between Unknown and I4
		//IL_00ac: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b3: Invalid comparison between Unknown and I4
		IType val = null;
		string stNamespace = null;
		bool flag = false;
		if (variable != null && variable.Type != null)
		{
			val = variable.Type;
			if ((int)val.Class == 28)
			{
				ISignature[] array = pcc.FindSignature(((object)val).ToString());
				if (array != null && array.Length == 1)
				{
					ISignature val2 = array[0];
					IPreCompileContext12 val3 = (IPreCompileContext12)(object)((pcc is IPreCompileContext12) ? pcc : null);
					ILibraryTable libraryTable = ((IPreCompileContext9)val3).LibraryTable;
					ILibraryTable3 val4 = (ILibraryTable3)(object)((libraryTable is ILibraryTable3) ? libraryTable : null);
					if (val4 != null && !string.IsNullOrEmpty(val2.LibraryPath))
					{
						stNamespace = ((ILibraryTable)val4).GetNamespaceOfLibrary(val2.LibraryPath, (IPreCompileContext9)(object)val3);
						flag = val4.GetQualifiedOnly(pcc, val2.LibraryPath);
					}
				}
			}
			else if ((int)val.Class == 16 || (int)val.Class == 17)
			{
				IExpression val5 = null;
				string text = null;
				if ((int)val.Class == 16)
				{
					val5 = ((IStringType)((val is IStringType) ? val : null)).LengthExpression;
					text = "STRING";
				}
				else
				{
					val5 = ((IWStringType)((val is IWStringType) ? val : null)).LengthExpression;
					text = "WSTRING";
				}
				if (val5 != null && !val5.IsLiteral)
				{
					IPreCompileContext12 val6 = (IPreCompileContext12)(object)((pcc is IPreCompileContext12) ? pcc : null);
					ILibraryTable libraryTable2 = ((IPreCompileContext9)val6).LibraryTable;
					ILibraryTable3 val7 = (ILibraryTable3)(object)((libraryTable2 is ILibraryTable3) ? libraryTable2 : null);
					if (val7 != null && !string.IsNullOrEmpty(signature.LibraryPath))
					{
						flag = val7.GetQualifiedOnly(pcc, signature.LibraryPath);
						if (flag)
						{
							string namespaceOfLibrary = ((ILibraryTable)val7).GetNamespaceOfLibrary(signature.LibraryPath, (IPreCompileContext9)(object)val6);
							text = text + "(" + namespaceOfLibrary + "." + ((IExprement)val5).ToString() + ")";
							val = (IType)(object)((ILanguageModelBuilder3)LMBuilder).ParseType(text, true);
						}
					}
				}
			}
		}
		IToolTipService obj = APEnvironment.CreateToolTipService();
		obj.SetToolTipCommentSizeCallback(new ToolTipCommentSizeCallback(ToolTipCommentSizeCallback));
		string stInfo = obj.CreateSymbolInfoToolTip(pcc, signature, variable);
		return new ItemInfo(localInstancePath, stInfo, val, stNamespace, flag);
	}

	private static void ToolTipCommentSizeCallback(out int? nCommentWidth, out int? nCommentHeight)
	{
		nCommentWidth = null;
		nCommentHeight = null;
		if (APEnvironment.Engine.OEMCustomization.HasValue("CFCEditor", "MaxTooltipCommentLength"))
		{
			nCommentWidth = APEnvironment.Engine.OEMCustomization.GetIntValue("CFCEditor", "MaxTooltipCommentLength");
		}
		if (APEnvironment.Engine.OEMCustomization.HasValue("CFCEditor", "MaxTooltipCommentRowCount"))
		{
			nCommentHeight = APEnvironment.Engine.OEMCustomization.GetIntValue("CFCEditor", "MaxTooltipCommentRowCount");
		}
	}

	private static IVariable FindVariableByExpressionText(IPreCompileContext pcc, string stExpressionText, Guid objectGuid, out ISignature signature)
	{
		signature = null;
		IIdentifierInfo[] identifierInfo = pcc.GetIdentifierInfo(objectGuid, stExpressionText);
		if (identifierInfo == null || identifierInfo.Length == 0)
		{
			return null;
		}
		signature = identifierInfo[0].Signature;
		return identifierInfo[0].Variable;
	}

	private static ISignature FindSignatureByTypeText(int projectHandle, Guid objectGuid, string stTypeText, KindOfCall kindOfCall)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected I4, but got Unknown
		switch ((int)kindOfCall)
		{
		case 0:
		case 2:
		case 3:
		case 4:
		{
			ISignature[] array3 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(projectHandle, objectGuid, stTypeText);
			if (array3 == null || array3.Length == 0)
			{
				return null;
			}
			return array3[0];
		}
		case 5:
		case 6:
		{
			int num2 = stTypeText.LastIndexOf('.');
			if (num2 < 0)
			{
				return null;
			}
			ISignature[] array4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(projectHandle, objectGuid, stTypeText.Substring(0, num2));
			if (array4 == null || array4.Length == 0)
			{
				return null;
			}
			return array4[0];
		}
		case 8:
		{
			int num = stTypeText.LastIndexOf('.');
			if (num < 0)
			{
				return null;
			}
			string text = stTypeText.Substring(0, num);
			string b = stTypeText.Substring(num + 1);
			ISignature[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(projectHandle, objectGuid, text);
			if (array == null || array.Length == 0)
			{
				return null;
			}
			ISignature[] subSignatures = array[0].SubSignatures;
			if (subSignatures == null)
			{
				return null;
			}
			ISignature[] array2 = subSignatures;
			foreach (ISignature val in array2)
			{
				if (string.Equals(val.OrgName, b, StringComparison.OrdinalIgnoreCase))
				{
					return val;
				}
			}
			return null;
		}
		default:
			return null;
		}
	}

	internal static IPreCompileContext GetPrecompileContext(int projectHandle, Guid objectGuid)
	{
		return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(GetApplicationGuid(projectHandle, objectGuid));
	}

	internal static Guid GetApplicationGuid(int projectHandle, Guid objectGuid)
	{
		Guid result = Guid.Empty;
		Guid guid = objectGuid;
		while (guid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, guid);
			Debug.Assert(metaObjectStub != null);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				result = guid;
				break;
			}
			guid = metaObjectStub.ParentObjectGuid;
		}
		return result;
	}

	internal static ICFCElement4 GetElementFromObject(IHost host, long elementId)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c2: Invalid comparison between Unknown and I4
		ICFCItem obj = host.ImplementationObject.Find(elementId);
		ICFCElement4 val = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
		Debug.Assert(val != null);
		string text = ((ICFCText)((ICFCElement)val).Texts[((ICFCElement)val).Inputs.Count + ((ICFCElement)val).Outputs.Count]).Text;
		string text2 = ((ICFCText)((ICFCElement)val).Texts[((ICFCElement)val).Inputs.Count + ((ICFCElement)val).Outputs.Count + 1]).Text;
		IEnumerable<ISignature2> enumerable = FindSignaturesByName(host.ProjectHandle, host.ObjectGuid, text, bForceLoadLibraries: true);
		Debug.Assert(enumerable != null);
		if (enumerable.Any())
		{
			ISignature2 val2 = enumerable.First();
			for (int num = ((ISignature)val2).AllInputs.Length - 1; num >= 0; num--)
			{
				if ((int)((ISignature)val2).POUType == 88 && ((ISignature)val2).AllInputs[num].HasAttribute("input_constant"))
				{
					ICFCParameter2 parameterFromSignature = GetParameterFromSignature(text2, ((ISignature)val2).AllInputs[num]);
					if (parameterFromSignature != null)
					{
						ICFCParameter2 obj2 = ((IEnumerable)((ICFCElement)val).Parameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => (int)p.Origin == 0 && ((ICFCParameter)p).Identifier.Equals(((ICFCParameter)parameterFromSignature).Identifier, StringComparison.InvariantCultureIgnoreCase));
						obj2.Category = parameterFromSignature.Category;
						obj2.Unit = parameterFromSignature.Unit;
						obj2.Min = parameterFromSignature.Min;
						obj2.Max = parameterFromSignature.Max;
						obj2.Description = parameterFromSignature.Description;
					}
				}
			}
		}
		return val;
	}

	internal static ICFCParameter2 GetParameterFromSignature(string stInstance, IVariable variable)
	{
		if (variable == null)
		{
			return null;
		}
		ICFCParameter2 val = APEnvironment.CreateCFCParameter();
		Debug.Assert(val != null);
		((ICFCParameter)val).Identifier = variable.OrgName;
		((ICFCParameter)val).Type = variable.Type;
		val.Category = GetValueFromAttribute(variable, CFCEditorAttributeProvider.ATTRIBUTE_PARAMETER_CATEGORY.Name);
		val.Max = GetValueFromAttribute(variable, CFCEditorAttributeProvider.ATTRIBUTE_PARAMETER_MAX.Name);
		val.Min = GetValueFromAttribute(variable, CFCEditorAttributeProvider.ATTRIBUTE_PARAMETER_MIN.Name);
		val.Unit = GetValueFromAttribute(variable, CFCEditorAttributeProvider.ATTRIBUTE_PARAMETER_UNIT.Name);
		val.Description = variable.Comment;
		val.Origin = (ParameterOrigin)0;
		val.Instance = stInstance;
		IExpression initial = variable.Initial;
		if (initial != null)
		{
			((ICFCParameter)val).InitialValue = ((IExprement)initial).ToString();
		}
		return val;
	}

	internal static string GetPOUName(int projectHandle, Guid objectGuid)
	{
		_ = string.Empty;
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, objectGuid);
		Debug.Assert(metaObjectStub != null);
		return metaObjectStub.Name;
	}

	internal static ICFCElement GetSourceConnectionMark(ICFCImplementationObject implObj, string name, long? doNotConsiderThisOneId, out bool ambiguous)
	{
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Expected O, but got Unknown
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			//IL_0074: Unknown result type (might be due to invalid IL or missing references)
			ICFCElement val3 = (ICFCElement)(object)((item is ICFCElement) ? item : null);
			if (val3 == null)
			{
				return false;
			}
			if (doNotConsiderThisOneId.HasValue && ((ICFCItem)val3).Id == doNotConsiderThisOneId.Value)
			{
				return false;
			}
			if (TypeGuidAttribute.FromObject((object)val3).Guid != APEnvironment.CFCSourceConnectionMarkTypeGuid)
			{
				return false;
			}
			Debug.Assert(val3.Texts != null);
			Debug.Assert(val3.Texts.Count == 1);
			string text = ((ICFCText)val3.Texts[0]).Text;
			return string.Equals(name, text, StringComparison.OrdinalIgnoreCase);
		});
		implObj.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		ICFCElement val = null;
		ambiguous = false;
		foreach (ICFCElement item in collectItemsVisitor.Result)
		{
			ICFCElement val2 = item;
			if (val == null)
			{
				val = val2;
			}
			else
			{
				ambiguous = true;
			}
		}
		return val;
	}

	internal static bool IsElementTextInputText(ICFCElement element, ICFCItem text)
	{
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		if (text == null)
		{
			throw new ArgumentNullException("text");
		}
		if (element.Texts.IndexOf(text.Id) < element.Inputs.Count)
		{
			return true;
		}
		return false;
	}

	internal static IEnumerable<ICFCItem> GetSinkConnectionMarks(ICFCImplementationObject implObj, string name)
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			//IL_0052: Unknown result type (might be due to invalid IL or missing references)
			ICFCElement val = (ICFCElement)(object)((item is ICFCElement) ? item : null);
			if (val == null)
			{
				return false;
			}
			if (TypeGuidAttribute.FromObject((object)val).Guid != APEnvironment.CFCSinkConnectionMarkTypeGuid)
			{
				return false;
			}
			Debug.Assert(val.Texts != null);
			Debug.Assert(val.Texts.Count == 1);
			string text = ((ICFCText)val.Texts[0]).Text;
			return string.Equals(name, text, StringComparison.OrdinalIgnoreCase);
		});
		implObj.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		return collectItemsVisitor.Result;
	}

	internal static string GetUniqueConnectionMarkName(ICFCImplementationObject implObj, string baseName, bool alwaysAppendNumber)
	{
		if (!alwaysAppendNumber && GetSourceConnectionMark(implObj, baseName, null, out var ambiguous) == null)
		{
			return baseName;
		}
		int num = 1;
		string text;
		while (true)
		{
			text = $"{baseName}-{num}";
			if (GetSourceConnectionMark(implObj, text, null, out ambiguous) == null)
			{
				break;
			}
			num++;
		}
		return text;
	}

	internal static ICFCConnection[] GetPageConnections(GfxEdAdapter adapter, Rectangle filterRect)
	{
		ConnectionRoutingVisitor connectionRoutingVisitor = new ConnectionRoutingVisitor(adapter, filterRect);
		adapter.Host.ImplementationObject.Accept((ICFCItemVisitor)(object)connectionRoutingVisitor);
		if (connectionRoutingVisitor.Connections == null)
		{
			return new LList<ICFCConnection>().ToArray();
		}
		return connectionRoutingVisitor.Connections;
	}

	internal static IEnumerable<ICFCPage> GetPages(ICFCImplementationObject implObj)
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is ICFCPage);
		implObj.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			yield return (ICFCPage)item;
		}
	}

	internal static IEnumerable<ICFCElement> GetPageElements(ICFCImplementationObject implObj, ICFCPage page, Guid searchGuid)
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is ICFCElement2 && ((ICFCElement2)item).OwningPage == page && TypeGuidAttribute.FromObject((object)item).Guid == searchGuid);
		implObj.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			yield return (ICFCElement)item;
		}
	}

	internal static IEnumerable<ICFCElement> GetPageElements(ICFCImplementationObject implObj, ICFCPage page)
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is ICFCElement2 && ((ICFCElement2)item).OwningPage == page);
		implObj.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		foreach (ICFCItem item in collectItemsVisitor.Result)
		{
			yield return (ICFCElement)item;
		}
	}

	internal static ICFCRoutingConnection CreateCFCRoutingConnection(long connectionId, long? correspondingPageId)
	{
		ICFCRoutingConnection2 obj = APEnvironment.CreateCFCRoutingConnection();
		((ICFCRoutingConnection)obj).ConnectionId = connectionId;
		((ICFCRoutingConnection)obj).CorrespondingPageId = correspondingPageId;
		return (ICFCRoutingConnection)(object)obj;
	}

	internal static long? GetSelectedPageId(IHost host)
	{
		if (host.SelectedPageIds == null || host.SelectedPageIds.Length != 1)
		{
			return null;
		}
		return host.SelectedPageIds[0];
	}

	internal static ICFCRoutingConnection CreateCFCRoutingConnection(long connectionId, IHost host)
	{
		long? selectedPageId = GetSelectedPageId(host);
		ICFCRoutingConnection2 obj = APEnvironment.CreateCFCRoutingConnection();
		((ICFCRoutingConnection)obj).ConnectionId = connectionId;
		((ICFCRoutingConnection)obj).CorrespondingPageId = selectedPageId;
		return (ICFCRoutingConnection)(object)obj;
	}

	internal static void RemoveConnectionOutOfRoutingTable(ICFCConnectionPathTable table, ICFCConnection connection, bool bConnectionDeleted)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		ICFCRoutingConnection2 val = null;
		val = (ICFCRoutingConnection2)((!(table is ICFCConnectionPathTable3)) ? ((object)APEnvironment.CreateCFCRoutingConnection()) : ((object)/*isinst with value type is only supported in some contexts*/));
		if (val != null && (!val.IsLocked || bConnectionDeleted))
		{
			RemoveJointFlagsIfNecessary(val, table);
			((ICFCRoutingConnection)val).ConnectionId = ((ICFCItem)connection).Id;
			table.RemoveConnection((ICFCRoutingConnection)(object)val);
		}
	}

	private static void RemoveJointFlagsIfNecessary(ICFCRoutingConnection2 connection, ICFCConnectionPathTable table)
	{
		//IL_011b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0122: Unknown result type (might be due to invalid IL or missing references)
		if (connection == null || table == null)
		{
			return;
		}
		ICFCPoint[] points = table.GetPoints((ICFCRoutingConnection)(object)connection);
		if (points == null)
		{
			return;
		}
		ICFCPoint obj = points.First();
		if (!points.Any((ICFCPoint p) => p.IsJoint))
		{
			return;
		}
		ICFCPoint lastJoint = (from p in points
			where p.IsJoint
			select p into q
			orderby Array.IndexOf(points, q)
			select q).Last();
		ICFCRoutingConnection[] connections = table.GetConnections((long?)null);
		foreach (ICFCRoutingConnection val in connections)
		{
			ICFCPoint[] points2 = table.GetPoints(val);
			if (val != connection && (points2 == null || ((object)points2.First()).Equals((object)obj)))
			{
				ICFCPoint val2 = points2.FirstOrDefault((ICFCPoint p) => ((object)p)?.Equals((object)lastJoint) ?? false);
				if (val2 != null)
				{
					val2.Flags = (PointFlags)(val2.Flags & -17);
				}
			}
		}
	}

	internal static void RemoveAssociatedConnectionsOutOfRoutingTable(ICFCRoutingImplementationObject impl, ICFCElement element)
	{
		foreach (ICFCConnection associatedConnection in GetAssociatedConnections((ICFCImplementationObject)(object)impl, element))
		{
			RemoveConnectionOutOfRoutingTable(impl.RoutingPaths, associatedConnection, bConnectionDeleted: false);
		}
	}

	internal static void RemoveAllAssociatedConnectionsOutOfRoutingTable(ICFCRoutingImplementationObject impl, ICFCElement element)
	{
		IList<ICFCConnection> associatedConnections = GetAssociatedConnections((ICFCImplementationObject)(object)impl, element);
		IEnumerable<ICFCConnection> source = ((IEnumerable)((ICFCImplementationObject)impl).Items).OfType<ICFCConnection>();
		foreach (ICFCConnection connection in associatedConnections)
		{
			RemoveConnectionOutOfRoutingTable(impl.RoutingPaths, connection, bConnectionDeleted: false);
			IEnumerable<ICFCConnection> enumerable = source.Where((ICFCConnection p) => p.SourcePinId == connection.SourcePinId && ((ICFCItem)p).Id != ((ICFCItem)connection).Id);
			if (enumerable == null || enumerable.Count() <= 0)
			{
				continue;
			}
			foreach (ICFCConnection item in enumerable)
			{
				RemoveConnectionOutOfRoutingTable(impl.RoutingPaths, item, bConnectionDeleted: false);
			}
		}
	}

	internal static void RemoveConnectionMarks(Action<IUndoableAction> action, IHost host, IEnumerable<long> selectedItems)
	{
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0074: Expected O, but got Unknown
		//IL_0240: Unknown result type (might be due to invalid IL or missing references)
		//IL_0247: Expected O, but got Unknown
		//IL_0096: Unknown result type (might be due to invalid IL or missing references)
		//IL_009d: Expected O, but got Unknown
		//IL_02a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_048f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0499: Expected O, but got Unknown
		//IL_04ad: Unknown result type (might be due to invalid IL or missing references)
		//IL_04b7: Expected O, but got Unknown
		//IL_04ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_034b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0355: Expected O, but got Unknown
		//IL_020c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0391: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(action != null);
		Debug.Assert(host != null);
		Debug.Assert(selectedItems != null);
		LHashSet<long> lHashSet = new LHashSet<long>();
		LDictionary<long, long> lDictionary = new LDictionary<long, long>();
		LDictionary<long, Guid?> lDictionary2 = new LDictionary<long, Guid?>();
		foreach (long selectedItem in selectedItems)
		{
			ICFCItem val = host.ImplementationObject.Find(selectedItem);
			Debug.Assert(val != null);
			string text = null;
			if (val is ICFCPin)
			{
				ICFCPin val2 = (ICFCPin)val;
				if (((ICFCItem)val2).OwningList.Owner is ICFCElement)
				{
					ICFCElement val3 = (ICFCElement)((ICFCItem)val2).OwningList.Owner;
					if (TypeGuidAttribute.FromObject((object)val3).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid || TypeGuidAttribute.FromObject((object)val3).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
					{
						Debug.Assert(val3.Texts != null);
						Debug.Assert(val3.Texts.Count > 0);
						text = ((ICFCText)val3.Texts[0]).Text;
					}
					else
					{
						IList<ICFCConnection> associatedConnections = GetAssociatedConnections(host.ImplementationObject, val2);
						if (associatedConnections != null)
						{
							foreach (ICFCConnection item in associatedConnections)
							{
								object owner = ((ICFCItem)item.SourcePin).OwningList.Owner;
								ICFCElement val4 = (ICFCElement)((owner is ICFCElement) ? owner : null);
								object owner2 = ((ICFCItem)item.DestinationPin).OwningList.Owner;
								ICFCElement val5 = (ICFCElement)((owner2 is ICFCElement) ? owner2 : null);
								if (val4 != null && TypeGuidAttribute.FromObject((object)val4).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
								{
									Debug.Assert(val4.Texts != null);
									Debug.Assert(val4.Texts.Count > 0);
									text = ((ICFCText)val4.Texts[0]).Text;
								}
								else if (val5 != null && TypeGuidAttribute.FromObject((object)val5).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
								{
									Debug.Assert(val5.Texts != null);
									Debug.Assert(val5.Texts.Count > 0);
									text = ((ICFCText)val5.Texts[0]).Text;
								}
							}
						}
					}
				}
			}
			else if (val is ICFCElement)
			{
				ICFCElement val6 = (ICFCElement)val;
				if (TypeGuidAttribute.FromObject((object)val6).Guid == APEnvironment.CFCSourceConnectionMarkTypeGuid || TypeGuidAttribute.FromObject((object)val6).Guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
				{
					Debug.Assert(val6.Texts != null);
					Debug.Assert(val6.Texts.Count > 0);
					text = ((ICFCText)val6.Texts[0]).Text;
				}
			}
			if (text == null)
			{
				continue;
			}
			bool ambiguous;
			ICFCElement sourceConnectionMark = GetSourceConnectionMark(host.ImplementationObject, text, null, out ambiguous);
			if (sourceConnectionMark == null)
			{
				continue;
			}
			IList<ICFCConnection> associatedConnections2 = GetAssociatedConnections(host.ImplementationObject, sourceConnectionMark);
			if (associatedConnections2 == null || associatedConnections2.Count == 0)
			{
				continue;
			}
			long sourcePinId = associatedConnections2[0].SourcePinId;
			IEnumerable<ICFCItem> sinkConnectionMarks = GetSinkConnectionMarks(host.ImplementationObject, text);
			if (sinkConnectionMarks == null)
			{
				continue;
			}
			foreach (ICFCItem item2 in sinkConnectionMarks)
			{
				if (!(item2 is ICFCElement))
				{
					continue;
				}
				IList<ICFCConnection> associatedConnections3 = Common.GetAssociatedConnections(host.ImplementationObject, (ICFCElement)item2);
				if (associatedConnections3 == null)
				{
					continue;
				}
				foreach (ICFCConnection item3 in associatedConnections3)
				{
					lDictionary[item3.DestinationPinId] = sourcePinId;
					if (item2 is ICFCItem5)
					{
						lDictionary2[item3.DestinationPinId] = ((ICFCItem5)item2).ElementGroupId;
					}
				}
			}
			lHashSet.Add(((ICFCItem)sourceConnectionMark).Id);
			foreach (ICFCItem item4 in sinkConnectionMarks)
			{
				lHashSet.Add(item4.Id);
			}
		}
		long[] array = new long[lHashSet.Count];
		lHashSet.CopyTo(array);
		action((IUndoableAction)(object)new RemoveAction(host, array, bAutoRemoveConnectedItems: true));
		foreach (KeyValuePair<long, long> item5 in lDictionary)
		{
			ICFCConnection val7 = APEnvironment.CreateCFCConnection();
			Debug.Assert(val7 != null);
			val7.SourcePin = (ICFCPin)host.ImplementationObject.Find(item5.Value);
			val7.DestinationPin = (ICFCPin)host.ImplementationObject.Find(item5.Key);
			if (lDictionary2.TryGetValue(item5.Key, out var value))
			{
				((ICFCItem5)val7).ElementGroupId = value;
			}
			action((IUndoableAction)(object)new AddAction(host, (ICFCItem)(object)val7, -1, bAlwaysAssignNewIds: false, assignPageId: true, (host.RoutingImplementationObject != null) ? host.RoutingImplementationObject.RoutingPaths : null));
		}
	}

	internal static IEnumerable<ICFCRoutingConnection> GetRoutingConnectionsByConnectionIds(IEnumerable<long> connectionIds, IHost host)
	{
		ICFCRoutingConnection[] routingConnections = host.RoutingImplementationObject.RoutingPaths.GetConnections((host.SelectedPageIds != null && host.SelectedPageIds.Length == 1) ? new long?(host.SelectedPageIds[0]) : null);
		foreach (long connectionId in connectionIds)
		{
			ICFCRoutingConnection val = routingConnections.FirstOrDefault((ICFCRoutingConnection p) => p.ConnectionId == connectionId);
			if (val != null)
			{
				yield return val;
			}
		}
	}

	internal static string GetValueFromAttribute(IVariable variable, string stAttributeName)
	{
		if (variable.HasAttribute(stAttributeName))
		{
			return variable.GetAttributeValue(stAttributeName);
		}
		return string.Empty;
	}

	internal static void UpdateValueFromAttribute(IVariable variable, string stAttributeName, Func<string> GetValue, Action<string> SetValue)
	{
		if (variable.HasAttribute(stAttributeName))
		{
			string attributeValue = variable.GetAttributeValue(stAttributeName);
			if (!attributeValue.Equals(GetValue(), StringComparison.InvariantCultureIgnoreCase))
			{
				SetValue(attributeValue);
			}
		}
	}

	internal static ICFCItem GetOwner(ICFCItem item)
	{
		if (item != null && item.OwningList != null && item.OwningList.Owner != null && item.OwningList.Owner is ICFCItem)
		{
			object owner = item.OwningList.Owner;
			return (ICFCItem)((owner is ICFCItem) ? owner : null);
		}
		return null;
	}

	internal static IEnumerable<string> ChunkUpTo(string str, int maxChunkSize)
	{
		for (int i = 0; i < str.Length; i += maxChunkSize)
		{
			yield return str.Substring(i, Math.Min(maxChunkSize, str.Length - i));
		}
	}

	internal static bool IsVariableExpression(string stText)
	{
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(stText, false, false, false, false);
		IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
		IParser2 val2 = (IParser2)(object)((obj is IParser2) ? obj : null);
		if (val2 != null && val2.ParseExpression() is IVariableExpression)
		{
			return true;
		}
		return false;
	}

	internal static bool IsOnLine(Point p1, Point p2, Point p, float width = 0.5f)
	{
		bool flag = false;
		using GraphicsPath graphicsPath = new GraphicsPath();
		using Pen pen = new Pen(Brushes.Black, width);
		graphicsPath.AddLine(p1, p2);
		return graphicsPath.IsOutlineVisible(p, pen);
	}
}
