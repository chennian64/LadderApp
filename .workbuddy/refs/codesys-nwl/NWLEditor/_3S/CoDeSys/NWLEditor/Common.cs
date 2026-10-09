#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.STObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class Common
{
	public static readonly Guid GUID_COMMANDINSERTNETWORK = new Guid("{30E83EE9-FC64-4a97-894A-C861B60334D1}");

	public static readonly Guid GUID_COMMANDINSERTBOX = new Guid("{1A674948-25A4-4420-8669-3660B1B9B51D}");

	public static readonly Guid GUID_COMMANDINSERTEMPTYBOX = new Guid("{5BA28864-E061-472b-86EB-6E056F990F09}");

	public static readonly Guid GUID_COMMANDINSERTEMPTYENENOBOX = new Guid("{3E1A1CDE-F53D-4761-A144-AEB0D3089786}");

	public static readonly Guid GUID_COMMANDINSERTEXECUTEBOX = new Guid("{133C60C9-905C-48D2-A19F-E99A38954BA9}");

	public static readonly Guid GUID_COMMANDINSERTCONVERSIONBOX = new Guid("{E73ED671-B674-4513-8B07-2EC380AB02B9}");

	public static readonly Guid GUID_COMMANDINSERTASSIGN = new Guid("{03D27E8B-F285-4463-A986-F5E9B262338D}");

	public static readonly Guid GUID_COMMANDINSERTINPUT = new Guid("{971EEAC5-E8E6-45ae-8C70-1C657E4EF38B}");

	public static readonly Guid GUID_COMMANDSETOUTPUT = new Guid("{97FF5A07-94E9-4e01-B9F1-B40929FB83AD}");

	public static readonly Guid GUID_COMMANDNEGATE = new Guid("{F749F995-845E-440c-985B-D5D96480AEC2}");

	public static readonly Guid GUID_COMMANDTRIGGER = new Guid("{BBEFD975-2BCE-4e70-959F-8FF2D29E9D96}");

	public static readonly Guid GUID_COMMANDSETRESET = new Guid("{EB93457F-CA4E-4454-9227-26FBA297A10D}");

	public static readonly Guid GUID_COMMANDINSERTBRANCH = new Guid("{D56FEFD5-F979-4f09-8D4E-51F1B6ECB70A}");

	public static readonly Guid GUID_COMMANDCONNECT = new Guid("{0032F780-19A7-48fc-A425-875F7A94FF52}");

	public static readonly Guid GUID_COMMANDDISCONNECT = new Guid("{08A9F07B-0F74-4cc0-8686-085BA3D5F8A4}");

	public static readonly Guid GUID_COMMANDINSERTJUMP = new Guid("{075B228E-F28A-4cb0-8D71-818E86CB9213}");

	public static readonly Guid GUID_COMMANDINSERTRETURN = new Guid("{855887F9-51C7-4517-A9E1-C844E9DC040F}");

	public static readonly Guid GUID_COMMANDINSERTCONTACT = new Guid("{0F4655B0-906C-4c58-8C20-47417AF9A4A4}");

	public static readonly Guid GUID_COMMANDINSERTCONTACTPARALLEL = new Guid("{57F76100-3AFA-4631-8D4C-244C02D4EED2}");

	public static readonly Guid GUID_COMMANDTOGGLENETWORKCOMMENTSTATE = new Guid("{147C903A-E420-40b4-9146-8A8B043E907E}");

	public static readonly Guid GUID_COMMANDUPDATEPARAMS = new Guid("{E52C8A1C-6CD3-4215-A65C-3CA0B0FCF8DC}");

	public static readonly Guid GUID_COMMANDINSERTILLINE = new Guid("{E0A53B0F-161C-4119-93D8-FFBEEC57EE63}");

	public static readonly Guid GUID_COMMANDDELETEILLINE = new Guid("{ED36BE20-2E35-46de-A1E9-939C104BE5B5}");

	public static readonly Guid GUID_COMMANDVIEWASFBD = new Guid("{13E3C3BF-8A66-4bf3-AFDE-69E6A3B09C53}");

	public static readonly Guid GUID_COMMANDVIEWASLD = new Guid("{E3245D0E-49BC-4272-9D6A-A49C7C65FBD9}");

	public static readonly Guid GUID_COMMANDVIEWASIL = new Guid("{F2D9D994-7393-43c4-9283-538C8F219761}");

	public static readonly Guid GUID_COMMANDREMOVEUNUSEDPARAMS = new Guid("{8EE67F5C-1758-405c-B94C-60B2577D2364}");

	public static readonly Guid GUID_COMMANDSETPARALLELBRANCHPOINT = new Guid("{8559F03A-8929-4CE9-8C8E-0289960B9342}");

	public static readonly Guid GUID_POUIMAGEPROPERTY = new Guid("{BB741845-1EC5-4be9-BB0D-2CF7058AF574}");

	public static readonly Guid GUID_COMMAND_GOTODEFINITION = new Guid("{D19A9182-FC62-4EA5-BD01-CAD58E092281}");

	public static readonly Guid GUID_TOOLBOXVIEWFACTORY = new Guid("{1C243B97-28C7-494b-BF6C-4B158342FA86}");

	public static readonly Guid GUID_COMMAND_INSERTINPUT = new Guid("{971EEAC5-E8E6-45ae-8C70-1C657E4EF38B}");

	public static readonly Guid GUID_EDITUNDO = new Guid("{9ECCAF22-3293-4165-943E-88C2C40B4A58}");

	public static readonly Guid GUID_EDITREDO = new Guid("{871B29A1-9E9F-47f9-A5CE-D56C40976743}");

	public static readonly Guid GUID_EDITCUT = new Guid("{586FB001-60CA-4dd1-A2F9-F9319EE13C95}");

	public static readonly Guid GUID_EDITCOPY = new Guid("{E76B8E0B-9247-41e7-93D5-80FE36AF9449}");

	public static readonly Guid GUID_EDITPASTE = new Guid("{73A7678B-2707-44f6-963B-8A4B3C05A331}");

	public static readonly Guid GUID_EDITDELETE = new Guid("{C5AAECF0-F55A-4864-871E-4584D1CCC9AF}");

	public static readonly Guid GUID_EDITSELECTALL = new Guid("{1C36CA5E-E26D-4edc-9AB7-C7D87690C328}");

	public static readonly Version V3_4_4_0 = new Version(3, 4, 4, 0);

	public static readonly Version V3_4_5_0 = new Version(3, 4, 5, 0);

	public static readonly Version V3_5_0_0 = new Version(3, 5, 0, 0);

	public static readonly Version V3_5_1_0 = new Version(3, 5, 1, 0);

	public static readonly Version V3_5_2_0 = new Version(3, 5, 2, 0);

	public static readonly string EXECUTEBOX_TYPE = "EXECUTE";

	public static readonly string ST_MINIMAL_NUMBER = "minimal_number";

	public static readonly string ST_DEFAULT_NUMBER = "default_number";

	private static readonly string ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS = "pin_presentation_order_inputs";

	private static readonly string ATTRIBUTE_PIN_PRESENTATION_ORDER_OUTPUTS = "pin_presentation_order_outputs";

	private static readonly char ATTRIBUTE_PIN_ORDER_SEPERATOR = '*';

	internal static Lazy<BranchHelper> BranchHelper = new Lazy<BranchHelper>(() => new BranchHelper());

	public static bool AreCommentsVisible
	{
		get
		{
			if (!Options.Singleton.ShowSymbolComment)
			{
				return Options.Singleton.ShowOperandComment;
			}
			return true;
		}
	}

	public static bool NewSemantics => CompilerVersionInVersionsRangeB();

	public static NWLEditor FocusedNWLEditor => UIHelper.GetFirstFocusedUiElement<NWLEditor>();

	public static NWLEditor NWLEditorInFront
	{
		get
		{
			if (((IEngine)APEnvironment.Engine).Frame == null)
			{
				return null;
			}
			IEditorView editorViewInFront = ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront;
			if (editorViewInFront != null && ((IView)editorViewInFront).Panes != null)
			{
				Control[] panes = ((IView)editorViewInFront).Panes;
				foreach (Control control in panes)
				{
					if (control is NWLEditor)
					{
						return control as NWLEditor;
					}
				}
			}
			return null;
		}
	}

	public static INWLImplementationObject EditedNWLObject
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
						if (val is INWLImplementationObject)
						{
							return (INWLImplementationObject)val;
						}
					}
				}
			}
			return null;
		}
	}

	public static bool IsEditingNWLObject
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
						if (Ad.ImplementationObjectType.IsAssignableFrom(c))
						{
							return true;
						}
					}
				}
			}
			return false;
		}
	}

	internal static char[] TokenDelimiters => ".[]()".ToCharArray();

	public static bool IsILDisabled(out bool bByHook)
	{
		bool flag = false;
		if (APEnvironment.Engine.OEMCustomization.HasValue("NWL", "ImplementationDisabledIL"))
		{
			flag = APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "ImplementationDisabledIL");
			bByHook = true;
		}
		else
		{
			flag = !Options.Singleton.EnableIL;
			bByHook = false;
		}
		return flag;
	}

	internal static IPreCompileContext GetPrecompileContext(Guid applicationGuid)
	{
		return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(applicationGuid);
	}

	public static bool InVersionsRangeA(Version version)
	{
		if (version < V3_4_5_0 || (version >= V3_5_0_0 && version < V3_5_2_0))
		{
			return true;
		}
		return false;
	}

	public static bool CompilerVersionInVersionsRangeB()
	{
		if ((APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)5, (ushort)0) && !APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)0, (ushort)0)) || APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0))
		{
			return true;
		}
		return false;
	}

	public static string GetVariableToDeclare(Guid guidObject, string stDeclarationText, out IType type)
	{
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Invalid comparison between Unknown and I4
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_005d: Invalid comparison between Unknown and I4
		type = null;
		string text = stDeclarationText.Trim();
		if (text.EndsWith(";"))
		{
			text = text.Remove(text.Length - 1);
		}
		IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
		IToken val2 = default(IToken);
		TokenType next = val.GetNext(ref val2);
		type = null;
		string tokenText = val.GetTokenText(val2);
		if ((int)next != 13)
		{
			return string.Empty;
		}
		if ((int)val.GetNext(ref val2) != 21)
		{
			val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text + ";", false, false, false, false);
			IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
			IParser3 val3 = (IParser3)(object)((obj is IParser3) ? obj : null);
			if (val3 != null)
			{
				IStatement obj2 = val3.ParseVariableDeclarationList();
				ISequenceStatement val4 = (ISequenceStatement)(object)((obj2 is ISequenceStatement) ? obj2 : null);
				if (val4 != null && val4.Statements.Length == 1)
				{
					IStatement obj3 = val4.Statements[0];
					IVariableDeclarationStatement val5 = (IVariableDeclarationStatement)(object)((obj3 is IVariableDeclarationStatement) ? obj3 : null);
					if (val5 != null)
					{
						type = val5.DeclaredType;
						IExpression[] variableNames = val5.VariableNames;
						if (variableNames != null && variableNames.Length == 1)
						{
							IExpression obj4 = variableNames[0];
							IVariableExpression val6 = (IVariableExpression)(object)((obj4 is IVariableExpression) ? obj4 : null);
							if (val6 != null)
							{
								return val6.Name;
							}
						}
					}
				}
			}
		}
		else
		{
			if (guidObject == Guid.Empty)
			{
				return string.Empty;
			}
			IPreCompileContext12[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).AllPreCompileContexts(true, false) as IPreCompileContext12[];
			IVariable val8 = default(IVariable);
			ISignature val9 = default(ISignature);
			IPrecompileScope val10 = default(IPrecompileScope);
			foreach (IPreCompileContext12 val7 in array)
			{
				if (((ICompileContextCommon)val7).GetSignature(guidObject) != null)
				{
					if (!((IPreCompileContext)val7).CreatePrecompileScope(guidObject).FindDeclaration(tokenText, ref val8, ref val9, ref val10) || val8 == null)
					{
						break;
					}
					type = val8.Type;
					return val8.OrgName;
				}
			}
		}
		return string.Empty;
	}

	public static ISignature2 FindSignatureByBoxName(int ProjectHandle, Guid ObjectGuid, string stType, out Operator opCallType, out Operator opCallTypePOU, out Instance instance, bool bForceLoadLibraries, bool bUseAppGuid)
	{
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Invalid comparison between Unknown and I4
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Invalid comparison between Unknown and I4
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Invalid comparison between Unknown and I4
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Invalid comparison between Unknown and I4
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Invalid comparison between Unknown and I4
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Invalid comparison between Unknown and I4
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Invalid comparison between Unknown and I4
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_0067: Invalid comparison between Unknown and I4
		//IL_0186: Unknown result type (might be due to invalid IL or missing references)
		//IL_018d: Invalid comparison between Unknown and I4
		//IL_00d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Invalid comparison between Unknown and I4
		//IL_00db: Unknown result type (might be due to invalid IL or missing references)
		//IL_00df: Invalid comparison between Unknown and I4
		ISignature val = null;
		opCallType = (Operator)0;
		opCallTypePOU = (Operator)0;
		instance = Instance.NotRequired;
		if (ObjectGuid == Guid.Empty)
		{
			return null;
		}
		string text = stType.ToUpperInvariant();
		ISignature[] array = FindSignaturesByName(ProjectHandle, ObjectGuid, text, bForceLoadLibraries, bUseAppGuid);
		Debug.Assert(array != null);
		if (array.Length != 0)
		{
			ISignature val2 = array[0];
			val = val2;
			Operator pOUType = val2.POUType;
			if ((int)pOUType <= 88)
			{
				if ((int)pOUType != 60)
				{
					if ((int)pOUType != 87)
					{
						if ((int)pOUType != 88)
						{
							goto IL_034f;
						}
						opCallType = (Operator)88;
						instance = Instance.Required;
					}
					else
					{
						opCallType = (Operator)87;
						instance = Instance.NotRequired;
					}
				}
				else
				{
					val = FindSignature(val2.ParentObjectGuid, out var _, bForceLoadLibraries: false);
					Debug.Assert(val != null);
					if (val.ObjectGuid == ObjectGuid)
					{
						opCallType = (Operator)60;
						instance = Instance.NotRequired;
					}
					else
					{
						pOUType = val.POUType;
						if ((int)pOUType != 87)
						{
							if ((int)pOUType != 88)
							{
								if ((int)pOUType == 93)
								{
									opCallType = (Operator)60;
									opCallTypePOU = (Operator)93;
									instance = Instance.NotRequired;
								}
								else
								{
									opCallType = (Operator)0;
									opCallTypePOU = (Operator)0;
									instance = Instance.NotRequired;
								}
							}
							else
							{
								opCallType = (Operator)60;
								opCallTypePOU = (Operator)88;
								instance = Instance.Required;
							}
						}
						else
						{
							opCallType = (Operator)60;
							opCallTypePOU = (Operator)0;
							instance = Instance.NotRequired;
						}
					}
				}
			}
			else if ((int)pOUType != 93)
			{
				if ((int)pOUType != 118)
				{
					if ((int)pOUType != 187)
					{
						goto IL_034f;
					}
					Debug.Fail("Not implemented yet.");
					instance = Instance.NotRequired;
				}
				else
				{
					opCallType = (Operator)118;
					bool flag = false;
					bool flag2 = false;
					bool flag3 = false;
					ISignature val3 = null;
					ISignature val4 = null;
					ISignature val5 = null;
					val4 = FindSignature(val2.ParentObjectGuid, out var precom2, bForceLoadLibraries: false);
					Debug.Assert(val4 != null);
					val5 = FindSignature(ObjectGuid, out precom2, bForceLoadLibraries: false);
					if (val5 != null && (int)val5.POUType == 88)
					{
						if (text.Contains(val5.Name + "."))
						{
							string stName = text.Replace(val5.Name + ".", "");
							ISignature[] array2 = FindSignaturesByName(ProjectHandle, ObjectGuid, stName, bForceLoadLibraries, bUseAppGuid);
							Debug.Assert(array2 != null);
							if (array2.Length != 0 && array2[0].ObjectGuid == val2.ObjectGuid)
							{
								flag3 = true;
							}
						}
						ISignature baseSignature = (ISignature)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetBaseSignature((ISignature2)(object)((val5 is ISignature2) ? val5 : null));
						if (baseSignature != null)
						{
							ISignature[] array3 = FindSignaturesByName(ProjectHandle, baseSignature.ObjectGuid, text, bForceLoadLibraries, bUseAppGuid);
							if (array3 != null && array3.Length != 0)
							{
								ISignature[] array4 = array;
								foreach (ISignature val6 in array4)
								{
									if (val6.ParentObjectGuid == baseSignature.ObjectGuid)
									{
										flag = true;
										val3 = val6;
										break;
									}
								}
							}
							if (text.Contains(baseSignature.Name + "."))
							{
								string stName2 = text.Replace(baseSignature.Name + ".", "");
								ISignature[] array5 = FindSignaturesByName(ProjectHandle, ObjectGuid, stName2, bForceLoadLibraries, bUseAppGuid);
								Debug.Assert(array5 != null);
								if (array5.Length != 0)
								{
									ISignature[] array4 = array;
									for (int i = 0; i < array4.Length; i++)
									{
										if (array4[i].ObjectGuid == val2.ObjectGuid)
										{
											flag3 = true;
										}
									}
								}
							}
						}
					}
					flag2 = val4.ObjectGuid == ObjectGuid;
					if (flag3)
					{
						instance = Instance.Required;
					}
					else if (flag && flag2)
					{
						instance = Instance.Required;
					}
					else if (flag2)
					{
						instance = Instance.CanBeEmpty;
					}
					else if (flag)
					{
						val = val3;
						instance = Instance.CanBeEmpty;
					}
					else
					{
						instance = Instance.Required;
					}
				}
			}
			else
			{
				opCallType = (Operator)93;
				instance = Instance.NotRequired;
			}
		}
		goto IL_0356;
		IL_0356:
		return (ISignature2)(object)((val is ISignature2) ? val : null);
		IL_034f:
		opCallType = (Operator)0;
		instance = Instance.NotRequired;
		goto IL_0356;
	}

	internal static ISignature[] FindSignaturesByName(int nProjectHandle, Guid callingObjectGuid, string stName, bool bForceLoadLibraries, bool bUseAppGuid)
	{
		ISignature[] array = null;
		array = ((!bUseAppGuid) ? ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, stName) : ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, Guid.Empty, callingObjectGuid, stName));
		int num = stName.LastIndexOf('.');
		if ((array == null || array.Length == 0) && num > 0)
		{
			try
			{
				string oldValue = stName.Substring(0, num);
				string empty = string.Empty;
				string typePrefix = GetTypePrefix(stName, callingObjectGuid);
				if (!string.IsNullOrEmpty(typePrefix))
				{
					empty = stName.Replace(oldValue, typePrefix);
					array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, empty);
					if ((array == null || array.Length == 0) && bUseAppGuid)
					{
						array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, Guid.Empty, callingObjectGuid, empty);
					}
				}
			}
			catch
			{
			}
		}
		if ((array == null || array.Length == 0) && bForceLoadLibraries)
		{
			ForceLoad();
			array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, stName);
		}
		return array;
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
					if (val2 != null)
					{
						return ((object)val2.Type).ToString();
					}
				}
			}
		}
		return string.Empty;
	}

	internal static ISignature FindSignature(Guid guidObject, out IPreCompileContext precom, bool bForceLoadLibraries)
	{
		ISignature val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
		if (val == null && bForceLoadLibraries)
		{
			ForceLoad();
			val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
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
		string[] array = new string[2] { ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS, ATTRIBUTE_PIN_PRESENTATION_ORDER_OUTPUTS };
		if (allVariables != null && !allVariables.Any((IVariable2 p) => ((IVariable)p).HasAttribute("pingroup")))
		{
			LList<IVariable2> lList = new LList<IVariable2>(allVariables.Length);
			IEnumerable<IVariable2> enumerable = allVariables.Where((IVariable2 p) => ((IVariable)p).GetFlag((VarFlag)2) || ((IVariable)p).GetFlag((VarFlag)8));
			IEnumerable<IVariable2> enumerable2 = allVariables.Where((IVariable2 p) => ((IVariable)p).GetFlag((VarFlag)4));
			string[] array2 = array;
			foreach (string text in array2)
			{
				IEnumerable<IVariable2> enumerable3 = ((text == ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS) ? enumerable : enumerable2);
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

	public static IVariable FindVariableByExpressionText(Guid objectGuid, IPreCompileContext pcc, string stExpressionText, out ISignature signature)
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
			IProject projectByLibraryId = LibManHelper.GetProjectByLibraryId(libraryPath);
			if (projectByLibraryId != null)
			{
				num = projectByLibraryId.Handle;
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
			return Icons.VarInputSmall;
		}
		if (variable.GetFlag((VarFlag)4))
		{
			return Icons.VarOutputSmall;
		}
		if (variable.GetFlag((VarFlag)8))
		{
			return Icons.VarInOutSmall;
		}
		if (variable.GetFlag((VarFlag)134217728))
		{
			return Icons.VarStatSmall;
		}
		if (variable.GetFlag((VarFlag)2097152))
		{
			return Icons.VarTempSmall;
		}
		if (variable.GetFlag((VarFlag)128))
		{
			return Icons.EnumSmall;
		}
		if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_TRANSITION))
			{
				return Icons.TransitionSmall;
			}
			return Icons.PropertySmall;
		}
		return Icons.VarSmall;
	}

	public static string GetAncestorPOUName(IMetaObjectStub metaObject)
	{
		while (metaObject.ParentObjectGuid != Guid.Empty)
		{
			metaObject = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(metaObject.ProjectHandle, metaObject.ParentObjectGuid);
			if (typeof(IPOUObject).IsAssignableFrom(metaObject.ObjectType))
			{
				return metaObject.Name;
			}
		}
		return string.Empty;
	}

	internal static string GetPOUName(int projectHandle, Guid objectGuid)
	{
		_ = string.Empty;
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, objectGuid);
		Debug.Assert(metaObjectStub != null);
		return metaObjectStub.Name;
	}

	public static Operator GetOperator(string stString)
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
		if (((int)val4.Type == 15 && (int)val.GetOperator(val4) != 121 && val2 != null && (int)val2.Type == 21) || ((int)val4.Type == 15 && (int)val.GetOperator(val4) == 121 && val2 != null && (int)val2.Type == 15 && (int)val.GetOperator(val2) == 183 && val3 != null && (int)val3.Type == 21))
		{
			return val.GetOperator(val4);
		}
		if (!IsConversionOperator(stString))
		{
			return (Operator)0;
		}
		return (Operator)184;
	}

	public static bool IsConversionOperator(string stType)
	{
		string text = stType.Trim();
		if (text != null)
		{
			return text.IndexOf("_TO_") >= 0;
		}
		return false;
	}

	public static string GetInstanceInitialization(Guid objGuid, string stInstanceName, string stComponent)
	{
		string result = string.Empty;
		if (stComponent != null)
		{
			IPreCompileContext val = null;
			((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(objGuid, ref val);
			if (val != null)
			{
				string text = null;
				text = (string.IsNullOrEmpty(stInstanceName) ? stComponent : stInstanceName);
				ISignature signature;
				IVariable val2 = FindVariableByExpressionText(objGuid, val, text, out signature);
				if (val2 != null)
				{
					result = GetInitialization(val2.Initial, stInstanceName, stComponent);
				}
			}
		}
		return result;
	}

	public static string GetInitialization(IExpression expression, string stInstanceName, string stComponent)
	{
		string result = string.Empty;
		if (expression != null)
		{
			if (expression is IStructureInitialization)
			{
				IAssignmentExpression[] compoInits = ((IStructureInitialization)((expression is IStructureInitialization) ? expression : null)).CompoInits;
				foreach (IAssignmentExpression val in compoInits)
				{
					if (((IExprement)val.LValue).ToString() == stComponent && !string.IsNullOrEmpty(stInstanceName))
					{
						result = ((IExprement)val.RValue).ToString();
						break;
					}
				}
			}
			else if (expression is ILiteralExpression)
			{
				result = ((IExprement)((expression is ILiteralExpression) ? expression : null)).ToString();
			}
		}
		return result;
	}

	public static int? GetBoxMainOutputIndex(IBoxTreeBox ibtb)
	{
		IOperand[] list = ibtb.Outputs.List;
		if (list.Length == 0)
		{
			return null;
		}
		for (int i = 0; i < list.Length; i++)
		{
			if (list[i] == null)
			{
				return i;
			}
		}
		return null;
	}

	public static void ChangeBoxMainOutputIndex(IBoxTreeBox ibtb, IOperand iop, int nIndex)
	{
		IOperand[] list = ibtb.Outputs.List;
		if (nIndex >= list.Length)
		{
			return;
		}
		for (int i = 0; i < list.Length; i++)
		{
			if (list[i] == null)
			{
				ibtb.Outputs.RemoveOutputItem(i);
				ibtb.Outputs.InsertOutputItem(i, iop);
				break;
			}
		}
		ibtb.Outputs.RemoveOutputItem(nIndex);
		ibtb.Outputs.InsertOutputItem(nIndex, (IOperand)null);
	}

	public static Pos ToPosition(string stPosition)
	{
		Pos result = Pos.None;
		if (Enum.IsDefined(typeof(Pos), stPosition))
		{
			result = (Pos)Enum.Parse(typeof(Pos), stPosition, ignoreCase: true);
		}
		return result;
	}

	public static bool IsLDBoxItem(object o)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		if (o is IToolBoxItem)
		{
			IToolBoxItem val = (IToolBoxItem)o;
			if (val != NWLToolBoxItem.Add2 && val != NWLToolBoxItem.Add3 && val != NWLToolBoxItem.Sub && val != NWLToolBoxItem.Mul && val != NWLToolBoxItem.Div && val != NWLToolBoxItem.Eq && val != NWLToolBoxItem.Ne && val != NWLToolBoxItem.Lt && val != NWLToolBoxItem.Le && val != NWLToolBoxItem.Gt && val != NWLToolBoxItem.Ge && val != NWLToolBoxItem.Rtrig && val != NWLToolBoxItem.Ftrig && val != NWLToolBoxItem.Rs && val != NWLToolBoxItem.Sr && val != NWLToolBoxItem.Ton && val != NWLToolBoxItem.Tof && val != NWLToolBoxItem.LDTon && val != NWLToolBoxItem.LDTof && val != NWLToolBoxItem.LDCtu && val != NWLToolBoxItem.LDCtd && val != NWLToolBoxItem.LDMove && val != NWLToolBoxItem.Ctu)
			{
				return val == NWLToolBoxItem.Ctd;
			}
			return true;
		}
		return false;
	}

	public static bool IsBooleanOperatorsBoxItem(object o)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Expected O, but got Unknown
		if (o is IToolBoxItem)
		{
			IToolBoxItem val = (IToolBoxItem)o;
			if (val != NWLToolBoxItem.And2 && val != NWLToolBoxItem.And3 && val != NWLToolBoxItem.Or2 && val != NWLToolBoxItem.Or3)
			{
				return val == NWLToolBoxItem.Xor2;
			}
			return true;
		}
		if (o is string)
		{
			string text = o.ToString().ToUpper();
			if (!(text == "AND") && !(text == "OR"))
			{
				return text == "XOR";
			}
			return true;
		}
		return false;
	}

	internal static long GetVisibleElementOfTree(int nProjectHandle, Guid guidObject, NWLDisplayMode dm, IBoxTree ibt, int nPos, bool bInput, bool bPreferBoxed, bool bText)
	{
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0381: Unknown result type (might be due to invalid IL or missing references)
		//IL_021e: Unknown result type (might be due to invalid IL or missing references)
		long result = -1L;
		if (ibt is IBoxTreeBox)
		{
			bool flag = true;
			IBoxTreeBox val = (IBoxTreeBox)(object)((ibt is IBoxTreeBox4) ? ibt : null);
			INWLTypeProvider obj = APEnvironment.CreateTypeProvider();
			obj.Initialize(nProjectHandle, guidObject);
			bool num = obj.Wired(val, dm, (TypeHandlingMode)1, true, (string[])null);
			string text = val.BoxType.ToUpperInvariant().Trim();
			if (num && (text == "AND" || text == "OR"))
			{
				flag = false;
			}
			if (flag)
			{
				if (bInput)
				{
					if (bPreferBoxed)
					{
						result = NWLElementPosition.Combine(((INWLItem)val).Id, bText ? 0 : 105553116266496L);
					}
					else
					{
						if (nPos == -1 || nPos > val.InputItemList.Length)
						{
							nPos = val.InputItemList.Length - 1;
						}
						result = ((nPos != -1) ? NWLElementPosition.Combine(((INWLItem)val.InputItemList[nPos]).Id, bText ? 0 : 17592186044416L) : NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L));
					}
				}
				else
				{
					if (nPos == -1 || nPos > val.Outputs.List.Length)
					{
						nPos = val.Outputs.List.Length - 1;
					}
					result = ((nPos != -1) ? NWLElementPosition.Combine(((INWLItem)val.Outputs.List[nPos]).Id, bText ? 0 : 35184372088832L) : NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L));
				}
			}
			else
			{
				if (nPos == -1 || nPos > val.InputItemList.Length)
				{
					nPos = val.InputItemList.Length - 1;
				}
				result = ((nPos != -1) ? NWLElementPosition.Combine(((INWLItem)val.InputItemList[nPos]).Id, bText ? 0 : 105553116266496L) : NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L));
			}
		}
		else if (ibt is IBoxTreeAssign)
		{
			IBoxTreeAssign val2 = (IBoxTreeAssign)(object)((ibt is IBoxTreeAssign) ? ibt : null);
			if (nPos == -1 || nPos > val2.Outputs.List.Length)
			{
				nPos = val2.Outputs.List.Length - 1;
			}
			IOperand val3 = val2.Outputs.List[nPos];
			result = ((((int)dm != 0 || (!(val3.Type == "BOOL") && !(val3.Type == "SAFEBOOL"))) && !val3.Flags.Return && !val3.Flags.Jump) ? NWLElementPosition.Combine(((INWLItem)val3).Id, bText ? 0 : 52776558133248L) : NWLElementPosition.Combine(((INWLItem)val3).Id, 105553116266496L));
		}
		else if (ibt is IBoxTreeOperand)
		{
			bool flag2 = false;
			IBoxTreeOperand val4 = (IBoxTreeOperand)(object)((ibt is IBoxTreeOperand) ? ibt : null);
			flag2 = ((!(val4.Operand is IOperand2)) ? (val4.Operand.Type == "BOOL" || val4.Operand.Type == "SAFEBOOL") : ((IOperand2)/*isinst with value type is only supported in some contexts*/).Boolean);
			result = (flag2 ? NWLElementPosition.Combine(((INWLItem)val4).Id, bText ? 0 : 105553116266496L) : ((!string.IsNullOrEmpty(val4.Operand.OperandExpr)) ? NWLElementPosition.Combine(((INWLItem)val4).Id, bText ? 0 : 70368744177664L) : NWLElementPosition.Combine(((INWLItem)val4).Id, 0L)));
		}
		else if (ibt is IBoxTreeDemux)
		{
			result = NWLElementPosition.Combine(GetElementPos(ibt, dm), 0L);
		}
		return result;
	}

	internal static bool GetEnByPropertyOrParam(IBoxTreeBox ibtb)
	{
		if (ibtb is IBoxTreeBox5 && ((IBoxTreeBox5)((ibtb is IBoxTreeBox5) ? ibtb : null)).En.HasValue)
		{
			return ((IBoxTreeBox5)((ibtb is IBoxTreeBox5) ? ibtb : null)).En.Value;
		}
		string[] names = ibtb.InputParams.Names;
		if (names.Length >= 1)
		{
			return names[0] == "EN";
		}
		return false;
	}

	internal static bool GetEnoByPropertyOrParam(IBoxTreeBox ibtb)
	{
		if (ibtb is IBoxTreeBox5 && ((IBoxTreeBox5)((ibtb is IBoxTreeBox5) ? ibtb : null)).Eno.HasValue)
		{
			return ((IBoxTreeBox5)((ibtb is IBoxTreeBox5) ? ibtb : null)).Eno.Value;
		}
		string[] names = ibtb.OutputParams.Names;
		if (names.Length >= 1)
		{
			return names[0] == "ENO";
		}
		return false;
	}

	internal static string[] CreateAndStuff(string stString, int nCount)
	{
		string[] array = new string[nCount];
		for (int i = 0; i < nCount; i++)
		{
			array[i] = stString;
		}
		return array;
	}

	internal static void GetBoxTypes(IBoxTreeBox ibtb, Guid objectGuid, out string[] stInputTypes, out string[] stOutputTypes)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Unknown result type (might be due to invalid IL or missing references)
		//IL_009e: Invalid comparison between Unknown and I4
		//IL_00f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fe: Invalid comparison between Unknown and I4
		//IL_00a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ae: Invalid comparison between Unknown and I4
		//IL_0104: Unknown result type (might be due to invalid IL or missing references)
		//IL_010e: Invalid comparison between Unknown and I4
		//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		LList<string> lList = new LList<string>();
		LList<string> lList2 = new LList<string>();
		stInputTypes = new string[0];
		stOutputTypes = new string[0];
		bool enByPropertyOrParam = GetEnByPropertyOrParam(ibtb);
		bool enoByPropertyOrParam = GetEnoByPropertyOrParam(ibtb);
		if ((int)GetOperator(ibtb.BoxType) != 0)
		{
			if (enByPropertyOrParam)
			{
				lList.Add("BOOL");
			}
			if (enoByPropertyOrParam)
			{
				lList2.Add("BOOL");
			}
			int nCount = (enByPropertyOrParam ? (ibtb.InputItemList.Length - 1) : ibtb.InputItemList.Length);
			IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(ibtb.BoxType, false, false, false, false);
			Operator val2 = (Operator)0;
			Operator val3 = (Operator)0;
			IToken val4 = default(IToken);
			val.GetNext(ref val4);
			if ((int)val4.Type == 15 && (int)val.GetOperator(val4) == 184)
			{
				val.GetConversion(val4, ref val2, ref val3);
				if ((int)val2 != 0)
				{
					lList.Add(val.GetOperatorText(val2).ToUpperInvariant());
				}
				if ((int)val3 != 0)
				{
					lList2.Add(val.GetOperatorText(val3).ToUpperInvariant());
				}
			}
			else if ((int)val4.Type == 15 && (int)val.GetOperator(val4) == 153)
			{
				lList.Add("INT");
				if (ibtb.InputItemList[enByPropertyOrParam ? 1 : 0].IsOperand())
				{
					IBoxTree obj = ibtb.InputItemList[enByPropertyOrParam ? 1 : 0];
					lList2.Add(((IBoxTreeOperand)((obj is IBoxTreeOperand) ? obj : null)).Operand.Type);
				}
				else
				{
					lList2.Add("INT");
				}
			}
			else
			{
				switch (ibtb.BoxType.ToUpperInvariant().Trim())
				{
				case "ADD":
				case "MUL":
				case "MIN":
				case "MAX":
					lList.AddRange(CreateAndStuff("INT", nCount));
					lList2.Add("INT");
					break;
				case "AND":
				case "OR":
				case "XOR":
				case "AND_THEN":
				case "OR_ELSE":
					lList.AddRange(CreateAndStuff("BOOL", nCount));
					lList2.Add("BOOL");
					break;
				case "MUX":
					lList.AddRange(CreateAndStuff("INT", nCount));
					lList2.Add("INT");
					break;
				case "SUB":
				case "DIV":
				case "+":
				case "-":
				case "*":
				case "/":
				case "ABS":
				case "MOD":
					lList.Add("INT");
					lList.Add("INT");
					lList2.Add("INT");
					break;
				case "EXPT":
					lList.Add("INT");
					lList.Add("INT");
					lList2.Add("REAL");
					break;
				case "EQ":
				case "NE":
				case "GT":
				case "GE":
				case "LT":
				case "LE":
				case "=":
				case "<>":
				case ">":
				case ">=":
				case "<":
				case "<=":
					lList.Add("INT");
					lList.Add("INT");
					lList2.Add("BOOL");
					break;
				case "ANDN":
				case "ORN":
				case "XORN":
				case "NOT":
				case "&":
				case "|":
					lList.Add("BOOL");
					lList2.Add("BOOL");
					break;
				case "ASIN":
				case "ACOS":
				case "ATAN":
				case "SQRT":
				case "SIN":
				case "COS":
				case "TAN":
				case "EXP":
				case "LOG":
				case "LN":
					lList.Add("LREAL");
					lList2.Add("LREAL");
					break;
				case "ROL":
				case "ROR":
				case "SHL":
				case "SHR":
					lList.Add("BYTE");
					lList.Add("BYTE");
					lList2.Add("BYTE");
					break;
				case "BITADR":
					lList.Add("BOOL");
					lList2.Add("DWORD");
					break;
				case "SEL":
					lList.Add("BOOL");
					lList.Add("INT");
					lList.Add("INT");
					lList2.Add("INT");
					break;
				case "LIMIT":
					lList.Add("INT");
					lList.Add("INT");
					lList.Add("INT");
					lList2.Add("INT");
					break;
				case "SIZEOF":
					lList.Add("INT");
					lList2.Add("INT");
					break;
				case "TRUNC":
					lList.Add("REAL");
					lList2.Add("DINT");
					break;
				case "TRUNC_INT":
					lList.Add("REAL");
					lList2.Add("INT");
					break;
				default:
					lList.Add("BOOL");
					lList2.Add("BOOL");
					break;
				}
			}
		}
		else
		{
			lList.AddRange(ibtb.InputParams.Types);
			lList2.AddRange(ibtb.OutputParams.Types);
		}
		if (lList.Count > 0)
		{
			stInputTypes = lList.ToArray();
		}
		if (lList2.Count > 0)
		{
			stOutputTypes = lList2.ToArray();
		}
	}

	public static int GetOutputBranch(LDictionary<int, BranchInformation> branches, int nSubNetwork)
	{
		if (branches != null)
		{
			foreach (KeyValuePair<int, BranchInformation> branch in branches)
			{
				if (branch.Value.Source == nSubNetwork)
				{
					return branch.Key;
				}
			}
		}
		return -1;
	}

	public static BranchInformation GetOutputBranchBySource(LDictionary<int, BranchInformation> branches, int iSubnetwork)
	{
		if (branches != null)
		{
			foreach (BranchInformation value in branches.Values)
			{
				if (value.Source == iSubnetwork)
				{
					return value;
				}
			}
		}
		return null;
	}

	public static int GetInputBranch(LDictionary<int, BranchInformation> branches, int nSubnetwork)
	{
		if (branches != null)
		{
			foreach (KeyValuePair<int, BranchInformation> branch in branches)
			{
				int[] destinations = branch.Value.Destinations;
				for (int i = 0; i < destinations.Length; i++)
				{
					if (destinations[i] == nSubnetwork)
					{
						return branch.Key;
					}
				}
			}
		}
		return -1;
	}

	public static BranchInformation GetInputBranchBySource(LDictionary<int, BranchInformation> branches, int nSubnetwork)
	{
		if (branches != null)
		{
			foreach (BranchInformation value in branches.Values)
			{
				int[] destinations = value.Destinations;
				for (int i = 0; i < destinations.Length; i++)
				{
					if (destinations[i] == nSubnetwork)
					{
						return value;
					}
				}
			}
		}
		return null;
	}

	public static void NormalizeNetwork(INetwork inw)
	{
		LList<BranchInformation> sortedList = new BranchExplorer(inw).SortedList;
		for (int num = sortedList.Count - 1; num >= 0; num--)
		{
			BranchInformation branchInformation = sortedList[num];
			if (branchInformation.Destinations.Length == 1)
			{
				IBoxTree tree = inw.GetTree(branchInformation.Source);
				IBoxTree tree2 = inw.GetTree(branchInformation.Destinations[0]);
				Debug.Assert(tree is IBoxTreeDemux, "Demultiplexer expected in the end of source network");
				Debug.Assert(((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).Input != null, "Input tree expected");
				if (tree2 is IBoxTreeDemux && ((IBoxTreeDemux)((tree2 is IBoxTreeDemux) ? tree2 : null)).VarId == ((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).VarId)
				{
					inw.SetTree(branchInformation.Source, ((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).Input);
					inw.RemoveNetworkItem(branchInformation.Destinations[0]);
				}
				else
				{
					tree = ((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).Input;
					BranchParentFinder branchParentFinder = new BranchParentFinder();
					tree2.Visit((IBoxTreeVisitor)(object)branchParentFinder);
					if (branchParentFinder.Parent != null)
					{
						branchParentFinder.Parent.SetInputTree(branchParentFinder.IndexInParent, tree);
						inw.SetTree(branchInformation.Source, tree2);
						inw.RemoveNetworkItem(branchInformation.Destinations[0]);
					}
				}
			}
		}
	}

	public static bool IsBoolean(IOperand iop)
	{
		if (iop != null)
		{
			if (!(iop.Type == "BOOL"))
			{
				return iop.Type == "SAFEBOOL";
			}
			return true;
		}
		return false;
	}

	public static long GetElementPos(IBoxTree ibt, NWLDisplayMode dmView)
	{
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		if (ibt is IBoxTreeAssign)
		{
			return NWLElementPosition.Combine(((INWLItem)((IBoxTreeAssign)((ibt is IBoxTreeAssign) ? ibt : null)).Outputs.List[0]).Id, 52776558133248L);
		}
		if (ibt is IBoxTreeBox)
		{
			return NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L);
		}
		if (ibt is IBoxTreeDemux)
		{
			return NWLElementPosition.Combine(((INWLItem)ibt).Id, 123145302310912L);
		}
		if (ibt is IBoxTreeTerminator)
		{
			return NWLElementPosition.Combine(((INWLItem)ibt).Id, 0L);
		}
		if (ibt is IBoxTreeParallel)
		{
			return NWLElementPosition.Combine(((INWLItem)ibt).Id, 0L);
		}
		if (((int)dmView == 0 && ibt is IBoxTreeOperand && ((IBoxTreeOperand)ibt).Operand.Type == "BOOL") || ((IBoxTreeOperand)ibt).Operand.Type == "SAFEBOOL")
		{
			return NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L);
		}
		return NWLElementPosition.Combine(((INWLItem)ibt).Id, 35184372088832L);
	}

	public static bool IsNegated(IFlags flags)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between Unknown and I4
		if (flags is IFlags2)
		{
			return (int)((IFlags2)((flags is IFlags2) ? flags : null)).Modifier == 1;
		}
		if (flags.Negation)
		{
			return !flags.Set;
		}
		return false;
	}

	public static void ReplaceBoxInput(IBoxTreeBox ibtb, int nIndex, IBoxTree ibt)
	{
		Debug.Assert(ibtb != null);
		IBoxTreeBox6 val = (IBoxTreeBox6)(object)((ibtb is IBoxTreeBox6) ? ibtb : null);
		if (val != null)
		{
			val.ReplaceInput(nIndex, ibt);
			return;
		}
		ibtb.RemoveInputItem(nIndex);
		ibtb.InsertInputItem(nIndex, ibt);
	}

	public static bool SignatureContainsDataFlowAttribute(IBoxTreeBox box, int nProjectHandle, Guid guidObject, VarFlag varflag)
	{
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		if (box == null)
		{
			return false;
		}
		ISignature2 val = null;
		ISignature[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, guidObject, box.BoxType);
		if (array != null && array.Length == 1)
		{
			ISignature obj = array[0];
			val = (ISignature2)(object)((obj is ISignature2) ? obj : null);
		}
		if (val != null)
		{
			IVariable[] array2 = (IVariable[])(object)LMM4_GetAllVariables(val, bForceLoadLibraries: false);
			foreach (IVariable val2 in array2)
			{
				if (val2.HasFlag(varflag) && val2.HasAttribute("dataflow"))
				{
					return true;
				}
			}
		}
		return false;
	}

	public static void GetIndicesToConnect(IBoxTreeBox ibtbToInsert, IBoxTreeBox ibtbInput, int nProjectHandle, Guid objectGuid, INWLImplementationObject impl, out int nIndexToInsert, out int nIndexInInput)
	{
		//IL_010f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		//IL_015d: Unknown result type (might be due to invalid IL or missing references)
		if (ibtbToInsert == null)
		{
			throw new ArgumentNullException("ibtbToInsert");
		}
		ISignature val = null;
		ISignature val2 = null;
		nIndexInInput = -1;
		nIndexToInsert = -1;
		string text = null;
		ISignature[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, objectGuid, ibtbToInsert.BoxType);
		if (array != null && array.Length == 1)
		{
			val = array[0];
		}
		if (ibtbInput != null)
		{
			array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, objectGuid, ibtbInput.BoxType);
			if (array != null && array.Length == 1)
			{
				val2 = array[0];
			}
		}
		IVariable[] array2 = null;
		if (val2 != null && val2 is ISignature2)
		{
			array2 = (IVariable[])(object)LMM4_GetAllVariables((ISignature2)(object)((val2 is ISignature2) ? val2 : null), bForceLoadLibraries: false);
			for (int i = 0; i < ibtbInput.OutputParams.Names.Length; i++)
			{
				string stVarName2 = ibtbInput.OutputParams.Names[i];
				IVariable val3 = array2.FirstOrDefault((IVariable p) => p.OrgName == stVarName2);
				if (val3 != null && val3.HasFlag((VarFlag)4) && !val3.HasFlag((VarFlag)8) && val3.HasAttribute("dataflow"))
				{
					nIndexInInput = i;
					break;
				}
			}
		}
		else if (ibtbInput is IBoxTree2)
		{
			string languageModelSnippet = ((IBoxTree2)ibtbInput).GetLanguageModelSnippet(impl);
			IPreCompileContext val4 = default(IPreCompileContext);
			((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(objectGuid, ref val4);
			if (val4 != null)
			{
				IIdentifierInfo[] identifierInfo = val4.GetIdentifierInfo(objectGuid, languageModelSnippet);
				if (identifierInfo != null && identifierInfo.Length != 0 && identifierInfo[0].Type != null)
				{
					TypeClass @class = identifierInfo[0].Type.Class;
					text = ((object)(TypeClass)(ref @class)).ToString();
				}
			}
		}
		else if (ibtbInput != null)
		{
			nIndexInInput = (GetBoxMainOutputIndex(ibtbInput).HasValue ? GetBoxMainOutputIndex(ibtbInput).Value : (-1));
		}
		IVariable[] array3 = null;
		if (val != null && val is ISignature2)
		{
			array3 = (IVariable[])(object)LMM4_GetAllVariables((ISignature2)(object)((val is ISignature2) ? val : null), bForceLoadLibraries: false);
			for (int j = 0; j < ibtbToInsert.InputParams.Names.Length; j++)
			{
				string stVarName = ibtbToInsert.InputParams.Names[j];
				IVariable val5 = array3.FirstOrDefault((IVariable p) => p.OrgName == stVarName);
				if (val5 != null && val5.HasFlag((VarFlag)10) && val5.HasAttribute("dataflow"))
				{
					nIndexToInsert = j;
					break;
				}
			}
		}
		if (nIndexInInput < 0 && ibtbInput != null)
		{
			int? boxMainOutputIndex = GetBoxMainOutputIndex(ibtbInput);
			if (boxMainOutputIndex.HasValue)
			{
				nIndexInInput = boxMainOutputIndex.Value;
			}
		}
		if (ibtbInput != null && nIndexToInsert < 0 && ibtbInput.OutputParams.Types != null && ibtbInput.OutputParams.Types.Count() > 0)
		{
			if (string.IsNullOrEmpty(text))
			{
				text = ibtbInput.OutputParams.Types[nIndexInInput];
			}
			LList<int> lList = new LList<int>();
			for (int k = 0; k < ibtbToInsert.InputParams.Types.Length; k++)
			{
				if (text.Equals(ibtbToInsert.InputParams.Types[k], StringComparison.InvariantCultureIgnoreCase))
				{
					lList.Add(k);
				}
			}
			if (lList.Any())
			{
				nIndexToInsert = lList.First();
			}
			else
			{
				nIndexToInsert = 0;
			}
		}
		if (nIndexInInput == -1 && nIndexToInsert == -1)
		{
			nIndexInInput = 0;
			nIndexToInsert = 0;
		}
	}

	public static void MoveCells(GfxCell cellParent, int iStart, int iEnd, int xOffset, int yOffset)
	{
		for (int i = iStart; i < iEnd; i++)
		{
			GfxCell gfxCell = cellParent.Cells[i];
			gfxCell.Location = new Point(gfxCell.Location.X + xOffset, gfxCell.Location.Y + yOffset);
		}
	}

	public static void MoveCells(long? nNetworkId, GfxCell cellParent, int xOffset, int yOffset)
	{
		foreach (GfxCell cell in cellParent.Cells)
		{
			if (nNetworkId.HasValue && cell.Tag is long)
			{
				NWLElementPosition.Split((long)cell.Tag, out var idElement, out var positionType);
				if (nNetworkId.Value == idElement && (positionType == 123145302310912L || positionType == 17592186044416L || positionType == 35184372088832L))
				{
					continue;
				}
			}
			cell.Location = new Point(cell.Location.X + xOffset, cell.Location.Y + yOffset);
		}
	}

	internal static Rectangle DrawParenthesis(Graphics graphics, int nExtensibleInputs, int nYTop, int nYBottom, int x, int xRight)
	{
		_ = Rectangle.Empty;
		if (nExtensibleInputs > 1)
		{
			xRight = x + 8;
			Point point = new Point(x, nYTop);
			Point point2 = new Point(xRight, nYTop);
			Point point3 = new Point(xRight, nYBottom);
			Point point4 = new Point(x, nYBottom);
			graphics.DrawLines(Pens.Black, new Point[4] { point, point2, point3, point4 });
		}
		int num = 5;
		Point point5 = new Point(xRight + num + 5, (nYTop + nYBottom) / 2);
		Point pt = new Point(point5.X - num, point5.Y);
		Point pt2 = new Point(point5.X + num, point5.Y);
		Point pt3 = new Point(point5.X, point5.Y - num);
		Point pt4 = new Point(point5.X, point5.Y + num);
		Rectangle result = new Rectangle(pt.X, pt3.Y, num * 2, num * 2);
		graphics.DrawLine(Pens.Black, pt, pt2);
		graphics.DrawLine(Pens.Black, pt3, pt4);
		return result;
	}

	internal static void ExecuteInsertInputCommand()
	{
		ICommandManager commandManager = ((IEngine)APEnvironment.Engine).CommandManager;
		ICommandManager obj = ((commandManager is ICommandManager2) ? commandManager : null);
		Debug.Assert(obj != null);
		ICommand command = obj.GetCommand(GUID_COMMANDINSERTINPUT);
		IStandardCommand val = (IStandardCommand)(object)((command is IStandardCommand) ? command : null);
		if (val != null)
		{
			string[] array = val.CreateBatchArguments();
			((ICommand)val).ExecuteBatch(array);
		}
	}

	internal static PrimaryPinGroup CreateMainPinGroup(IBoxTreeBox ibtb)
	{
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Invalid comparison between Unknown and I4
		//IL_00d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00df: Invalid comparison between Unknown and I4
		//IL_0153: Unknown result type (might be due to invalid IL or missing references)
		//IL_015a: Invalid comparison between Unknown and I4
		//IL_035e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0365: Invalid comparison between Unknown and I4
		//IL_0368: Unknown result type (might be due to invalid IL or missing references)
		//IL_036f: Invalid comparison between Unknown and I4
		//IL_0372: Unknown result type (might be due to invalid IL or missing references)
		//IL_0379: Invalid comparison between Unknown and I4
		//IL_037c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0383: Invalid comparison between Unknown and I4
		PrimaryPinGroup primaryPinGroup = new PrimaryPinGroup(((INWLItem)ibtb).Id);
		IBoxTree[] inputItemList = ibtb.InputItemList;
		IBoxTreeBox6 val = (IBoxTreeBox6)(object)((ibtb is IBoxTreeBox6) ? ibtb : null);
		IOperand[] list = ibtb.Outputs.List;
		IParamList inputParams = ibtb.InputParams;
		IParamList outputParams = ibtb.OutputParams;
		bool enByPropertyOrParam = GetEnByPropertyOrParam(ibtb);
		bool enoByPropertyOrParam = GetEnoByPropertyOrParam(ibtb);
		string anyType = Strings.AnyType;
		LList<string> lList = null;
		LList<string> lList2 = null;
		LList<string> lList3 = null;
		if ((int)ibtb.CallType == 44)
		{
			lList = new LList<string> { "G", "IN0", "IN1" };
			lList2 = new LList<string> { "BOOL", anyType, anyType };
			lList3 = new LList<string>
			{
				Strings.HintOperatorSelG,
				Strings.HintOperatorSelIn0,
				Strings.HintOperatorSelIn1
			};
		}
		else if ((int)ibtb.CallType == 39)
		{
			lList = new LList<string> { "MN", "IN", "MX" };
			lList2 = new LList<string> { anyType, anyType, anyType };
			lList3 = new LList<string>
			{
				Strings.HintOperatorLimitMn,
				Strings.HintOperatorLimitIn,
				Strings.HintOperatorLimitMx
			};
		}
		else if ((int)ibtb.CallType == 43)
		{
			lList = new LList<string> { "K" };
			lList2 = new LList<string> { anyType };
			lList3 = new LList<string> { Strings.HintOperatorMuxK };
		}
		if (enByPropertyOrParam)
		{
			if (lList == null)
			{
				lList = new LList<string>();
			}
			lList.Insert(0, "EN");
			if (lList2 == null)
			{
				lList2 = new LList<string>();
			}
			lList2.Insert(0, "BOOL");
			if (lList3 == null)
			{
				lList3 = new LList<string>();
			}
			lList3.Insert(0, string.Empty);
		}
		for (int i = 0; i < ibtb.InputItemList.Length; i++)
		{
			string stName;
			string text;
			string text2;
			if (i < inputParams.Names.Length)
			{
				stName = inputParams.Names[i];
				text = inputParams.Types[i];
				text2 = string.Empty;
			}
			else
			{
				stName = (text = (text2 = string.Empty));
			}
			if (lList != null && i < lList.Count)
			{
				stName = lList[i];
				text = lList2[i];
				text2 = lList3[i];
				if (!string.IsNullOrEmpty(text2))
				{
					text2 = text + "\r\n" + text2;
				}
			}
			InputPin inputPin = new InputPin(stName, text, text2, i, inputItemList[i], (val != null) ? val.InputFlags[i] : null);
			if (enByPropertyOrParam && i == 0)
			{
				inputPin.PinAttribute |= PinAttribute.En;
			}
			primaryPinGroup.AddPin(inputPin);
		}
		for (int j = 0; j < list.Length; j++)
		{
			IOperand val2 = list[j];
			if (j < outputParams.Names.Length)
			{
				string stName2 = outputParams.Names[j];
				string stType = outputParams.Types[j];
				string empty = string.Empty;
				OutputPin outputPin = new OutputPin(stName2, stType, empty, j, val2);
				if (val2 == null)
				{
					outputPin.PinAttribute |= PinAttribute.MainOutput;
				}
				if (enoByPropertyOrParam && j == 0)
				{
					outputPin.PinAttribute |= PinAttribute.Eno;
				}
				primaryPinGroup.AddPin(outputPin);
			}
		}
		if ((list.Length == 0 || (list.Length == 1 && enByPropertyOrParam && !enoByPropertyOrParam && outputParams.Names.Length == 0)) && (int)ibtb.CallType != 88 && (int)ibtb.CallType != 93 && (int)ibtb.CallType != 60 && (int)ibtb.CallType != 121)
		{
			OutputPin outputPin2 = new OutputPin(string.Empty, string.Empty, string.Empty, 0, null);
			outputPin2.PinAttribute |= PinAttribute.MainOutput;
			primaryPinGroup.AddPin(outputPin2);
		}
		return primaryPinGroup;
	}

	internal static INWLItem FindItem(INWLImplementationObject implObj, long nIdToFind)
	{
		if (implObj == null)
		{
			return null;
		}
		INWLItem val = null;
		INetwork[] networkList = implObj.NetworkList;
		for (int i = 0; i < networkList.Length; i++)
		{
			val = networkList[i].GetItemById(nIdToFind);
			if (val != null)
			{
				break;
			}
		}
		return val;
	}

	internal static IList<T> CollectCells<T>(GfxCellCollection cells)
	{
		LList<T> lList = new LList<T>();
		if (!typeof(GfxCell).IsAssignableFrom(typeof(T)))
		{
			return lList;
		}
		foreach (GfxCell cell in cells)
		{
			if (cell.GetType().Equals(typeof(T)))
			{
				lList.Add((T)(object)cell);
			}
			GfxCellCollection cells2 = cell.Cells;
			if (cells2 != null && cells2.Any())
			{
				lList.AddRange(CollectCells<T>(cells2));
			}
		}
		return lList;
	}

	internal static bool IsCellAffectedByPosition(NWLSTSnippetCell cell, long nPosition)
	{
		ISTImplementationObject sTImplementationObject = cell.STImplementationObject;
		for (int i = 0; i < sTImplementationObject.TextDocument.LineCount; i++)
		{
			if (sTImplementationObject.TextDocument.GetLineId(i) == nPosition)
			{
				return true;
			}
		}
		return false;
	}

	internal static IList<long> CellAffectedPositions(NWLSTSnippetCell cell)
	{
		if (cell == null || cell.STImplementationObject == null)
		{
			return null;
		}
		LList<long> lList = new LList<long>();
		ISTImplementationObject sTImplementationObject = cell.STImplementationObject;
		for (int i = 0; i < sTImplementationObject.TextDocument.LineCount; i++)
		{
			long lineId = sTImplementationObject.TextDocument.GetLineId(i);
			lList.Add(lineId);
		}
		return lList;
	}

	internal static void DrawPageBreakLabel(Graphics g, string stPageBreakLabel, Point ptPageBreak, bool bLeftToRight)
	{
		Brush white = Brushes.White;
		Brush darkGray = Brushes.DarkGray;
		using Font font = new Font("Arial", 6f);
		SizeF sizeF = g.MeasureString(stPageBreakLabel, font);
		int num = (int)sizeF.Height;
		int num2 = (int)sizeF.Width;
		Point point = Point.Empty;
		Rectangle empty = Rectangle.Empty;
		Point[] array = new Point[3];
		if (bLeftToRight)
		{
			array[0].X = ptPageBreak.X - num;
			array[0].Y = (int)((double)ptPageBreak.Y - (double)num * 1.5);
			array[1].X = (int)((double)ptPageBreak.X - (double)num * 0.5);
			array[1].Y = (int)((float)ptPageBreak.Y - sizeF.Height);
			array[2].X = ptPageBreak.X - num;
			array[2].Y = (int)((double)ptPageBreak.Y - (double)num * 0.5);
			point = new Point(ptPageBreak.X - num2 - num, (int)((double)ptPageBreak.Y - (double)num * 1.5));
			empty = new Rectangle(ptPageBreak.X - num2 - num, (int)((double)ptPageBreak.Y - (double)num * 1.5), num2, num);
		}
		else
		{
			array[0].X = ptPageBreak.X + num;
			array[0].Y = (int)((double)ptPageBreak.Y - (double)num * 1.5);
			array[1].X = (int)((double)ptPageBreak.X + (double)num * 0.5);
			array[1].Y = (int)((float)ptPageBreak.Y - sizeF.Height);
			array[2].X = ptPageBreak.X + num;
			array[2].Y = (int)((double)ptPageBreak.Y - (double)num * 0.5);
			point.X = ptPageBreak.X + num;
			point.Y = ptPageBreak.Y - (int)(sizeF.Height * 1.5f);
			empty = new Rectangle(ptPageBreak.X + num, (int)((float)ptPageBreak.Y - (float)num * 1.5f), num2, num);
		}
		g.FillRectangle(darkGray, empty);
		g.FillPolygon(darkGray, array);
		g.DrawString(stPageBreakLabel, font, white, point);
	}

	internal static bool IsEmptyStatement(IILStatement ilStatement)
	{
		if ((string.IsNullOrEmpty(ilStatement.Operator) || string.IsNullOrEmpty(ilStatement.Operator.Trim())) && (string.IsNullOrEmpty(ilStatement.Operand.OperandExpr) || string.IsNullOrEmpty(ilStatement.Operand.OperandExpr.Trim())))
		{
			if (!string.IsNullOrEmpty(ilStatement.PreFix))
			{
				return string.IsNullOrEmpty(ilStatement.PreFix.Trim());
			}
			return true;
		}
		return false;
	}

	public static bool IsSafeType(string stType)
	{
		if (!string.IsNullOrEmpty(stType) && stType.StartsWith("SAFE", StringComparison.OrdinalIgnoreCase))
		{
			return true;
		}
		if (stType == SafetyTypes.stSAFEBOOL || stType == SafetyTypes.stSAFEBYTE || stType == SafetyTypes.stSAFEINT || stType == SafetyTypes.stSAFEWORD || stType == SafetyTypes.stSAFEDWORD || stType == SafetyTypes.stSAFEDINT || stType == SafetyTypes.stSAFETIME)
		{
			return true;
		}
		return false;
	}

	public static bool IsFormatInClipboard(string stFormat)
	{
		return Clipboard.GetDataObject().GetDataPresent(stFormat);
	}

	public static bool IsShortened(INWLOnlineValue onlineValue, object value, IConverterToIEC converter)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			if (onlineValue.VarRef.WatchExpression.Type != null)
			{
				_ = ((IType)onlineValue.VarRef.WatchExpression.Type).Class;
			}
			bool bShorten = true;
			GetTextDisplay(value, onlineValue.VarRef.WatchExpression.Type, onlineValue, converter, ref bShorten);
			return bShorten;
		}
		catch
		{
			return false;
		}
	}

	public static string GetValueDisplay(IVarRef varRef, IConverterToIEC converter, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Invalid comparison between Unknown and I4
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			TypeClass val = (TypeClass)29;
			if (varRef.WatchExpression.Type != null)
			{
				val = (((int)((IType)varRef.WatchExpression.Type).Class != 24) ? ((IType)varRef.WatchExpression.Type).Class : ((IType)varRef.WatchExpression.Type.BaseType).Class);
			}
			return converter.GetLiteralText(value, val);
		}
		catch
		{
			return "???";
		}
	}

	public static string GetTextDisplay(object value, ICompiledType type, INWLOnlineValue inwlOnlineValue, IConverterToIEC converter, ref bool bShorten)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between Unknown and I4
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Expected I4, but got Unknown
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Invalid comparison between Unknown and I4
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_012a: Unknown result type (might be due to invalid IL or missing references)
		TypeClass @class = ((IType)type).Class;
		if ((int)@class == 23 || (int)@class == 24)
		{
			@class = ((IType)type.DeRefType).Class;
		}
		try
		{
			switch (@class - 14)
			{
			case 2:
			case 3:
			{
				string literalText = (string)value;
				char c = (((int)@class == 16) ? '\'' : '"');
				if ((literalText.Length > Options.Singleton.MonitoringStringLength) & bShorten)
				{
					literalText = literalText.Substring(0, Options.Singleton.MonitoringStringLength);
				}
				else
				{
					bShorten = false;
				}
				literalText = c + literalText;
				if (!bShorten)
				{
					literalText += c;
				}
				return literalText;
			}
			case 0:
			case 1:
			{
				string literalText = ((!(value is float num)) ? ((!(value is double num2)) ? converter.GetLiteralText(value, @class) : num2.ToString("G" + Options.Singleton.MonitoringFloatPrecision, NumberFormatInfo.InvariantInfo)) : num.ToString("G" + Options.Singleton.MonitoringFloatPrecision, NumberFormatInfo.InvariantInfo));
				string literalText2 = converter.GetLiteralText(value, @class);
				bShorten = literalText != literalText2;
				return literalText;
			}
			default:
			{
				string literalText = converter.GetLiteralText(value, @class);
				if (inwlOnlineValue != null && inwlOnlineValue is NWLConstantOnlineValue nWLConstantOnlineValue)
				{
					nWLConstantOnlineValue.Valid = true;
					if (value is bool)
					{
						nWLConstantOnlineValue.Value = (((bool)value) ? 1u : 0u);
					}
					else if (value is int)
					{
						nWLConstantOnlineValue.Value = (uint)(int)value;
					}
					else if (value is short)
					{
						nWLConstantOnlineValue.Value = (uint)(short)value;
					}
					else if (value is sbyte)
					{
						nWLConstantOnlineValue.Value = (uint)(sbyte)value;
					}
					else if (value is uint)
					{
						nWLConstantOnlineValue.Value = (uint)value;
					}
					else if (value is ushort)
					{
						nWLConstantOnlineValue.Value = (ushort)value;
					}
					else if (value is byte)
					{
						nWLConstantOnlineValue.Value = (byte)value;
					}
					else
					{
						nWLConstantOnlineValue.Value = 0u;
						nWLConstantOnlineValue.Valid = false;
					}
				}
				bShorten = false;
				return literalText;
			}
			}
		}
		catch
		{
			bShorten = false;
			return "Exception";
		}
	}

	public static bool IsHidden(IVariable variable)
	{
		if (variable == null)
		{
			return true;
		}
		return variable.HasAttribute(CompileAttributes.ATTRIBUTE_HIDE);
	}

	internal static string GetVariableType(IVariable ivar)
	{
		string text = ((object)ivar.Type).ToString();
		try
		{
			if (text.StartsWith("PARAMS", StringComparison.InvariantCultureIgnoreCase) && text.LastIndexOf(")") > 0)
			{
				text = ((text.LastIndexOf(")") + 5 > text.Length) ? ((object)ivar.Type).ToString() : text.Substring(text.LastIndexOf(")") + 5));
			}
		}
		catch (Exception)
		{
			text = ((object)ivar.Type).ToString();
		}
		return text;
	}

	internal static bool IsEqualArray(string[] stNewInputParams, string[] stOldInputParams)
	{
		if (stNewInputParams != null && stOldInputParams != null)
		{
			return stNewInputParams.Length == stOldInputParams.Length;
		}
		return false;
	}
}
