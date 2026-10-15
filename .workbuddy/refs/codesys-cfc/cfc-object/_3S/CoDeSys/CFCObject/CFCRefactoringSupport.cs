using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Text.RegularExpressions;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{B38B5F0F-248A-4D83-9753-E1BA9093189C}")]
public class CFCRefactoringSupport : IAdditionalCrossReferenceProvider
{
	private IEnumerable<ICrossReferenceNode> GetAdditionalCrossReferences(Predicate<string> matcher, Guid guidObject, CrossRefSearchType searchType, CrossRefOccurence occurence, CrossReferenceMatchType matchType, Guid guidApplication)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cb: Unknown result type (might be due to invalid IL or missing references)
		LList<ICrossReferenceNode> lList = new LList<ICrossReferenceNode>();
		IProject primaryProject = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject;
		if (primaryProject == null)
		{
			return lList;
		}
		if (!((Enum)occurence).HasFlag((Enum)(object)(CrossRefOccurence)2))
		{
			return lList;
		}
		if (!((Enum)matchType).HasFlag((Enum)(object)(CrossReferenceMatchType)1))
		{
			return lList;
		}
		if (((Enum)searchType).HasFlag((Enum)(object)(CrossRefSearchType)1) || ((Enum)searchType).HasFlag((Enum)(object)(CrossRefSearchType)2))
		{
			Guid[] allObjects = ((IObjectManager)APEnvironment.ObjectMgr).GetAllObjects(primaryProject.Handle);
			Guid guidApp = Guid.Empty;
			Guid[] array = allObjects;
			foreach (Guid guid in array)
			{
				IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(primaryProject.Handle, guid);
				if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					guidApp = guid;
				}
				CreateCrossRefNode(matcher, lList, primaryProject, guidApp, guid, guidObject, metaObjectStub, searchType);
			}
		}
		return lList;
	}

	private static void CreateCrossRefNode(Predicate<string> matcher, LList<ICrossReferenceNode> nodes, IProject proj, Guid guidApp, Guid guid, Guid guidObject, IMetaObjectStub mos, CrossRefSearchType searchType)
	{
		//IL_0658: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_015c: Unknown result type (might be due to invalid IL or missing references)
		//IL_049d: Unknown result type (might be due to invalid IL or missing references)
		//IL_018a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0190: Invalid comparison between Unknown and I4
		//IL_051c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0526: Expected O, but got Unknown
		if (mos.ObjectType.GetProperty("Implementation") != null)
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(proj.Handle, guid);
			PropertyInfo property = ((object)objectToRead.Object).GetType().GetProperty("Implementation");
			ICFCImplementationObject val = null;
			if (property != null)
			{
				object value = property.GetValue(objectToRead.Object, null);
				val = (ICFCImplementationObject)((value is ICFCImplementationObject) ? value : null);
				if (val != null)
				{
					foreach (ICFCElement item in ((IEnumerable)val.Items).OfType<ICFCElement>())
					{
						if (((Enum)searchType).HasFlag((Enum)(object)(CrossRefSearchType)1) && (item is CFCSelectorElement || item is CFCComposerElement))
						{
							string text = ((item is CFCSelectorElement) ? ((ICFCText)/*isinst with value type is only supported in some contexts*/).Text : ((ICFCText)/*isinst with value type is only supported in some contexts*/).Text);
							if (matcher(text))
							{
								ISourcePosition val2 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateSourcePosition(proj.Handle, guidObject, ((ICFCItem)item).Id, (short?)null, (short)text.Length);
								IAccessInfo2 val3 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateAccessInfo(val2, (AccessFlag)4, guidApp, guid);
								nodes.Add(((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateNode(text, (IAccessInfo)(object)val3, (CrossRefSearchType)1, (CrossRefOccurence)2, (CrossReferenceMatchType)1));
							}
						}
						if (((Enum)searchType).HasFlag((Enum)(object)(CrossRefSearchType)2))
						{
							if (item is CFCBoxElement && (int)((CFCBoxElement)(object)item).KindOfCall == 1)
							{
								continue;
							}
							int num = 0;
							if (item is CFCBoxElement)
							{
								num = item.Inputs.Count + item.Outputs.Count;
							}
							else if (item is CFCComposerElement)
							{
								num = item.Inputs.Count;
							}
							string stText = string.Empty;
							for (int i = 0; i < item.Inputs.Count; i++)
							{
								ICFCConnection inputConnection = (item as AbstractCFCElement).GetInputConnection(i);
								ICFCItem obj = item.Texts[i];
								ICFCText val4 = (ICFCText)(object)((obj is ICFCText) ? obj : null);
								stText = val4.Text;
								if (inputConnection != null || !matcher(stText))
								{
									continue;
								}
								ISignature val5 = null;
								val5 = ((!(item is CFCOutputElement)) ? GetSignature(proj.Handle, guid, ((ICFCText)/*isinst with value type is only supported in some contexts*/).Text) : GetSignatureByIdentifier(guid, stText));
								if (val5 != null)
								{
									IVariable val6 = val5.All.FirstOrDefault((IVariable p) => p.OrgName.Equals(stText, StringComparison.InvariantCultureIgnoreCase));
									if (val6 != null)
									{
										ISourcePosition val7 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateSourcePosition(proj.Handle, guid, ((ICFCItem)val4).Id, (short?)null, (short)stText.Length);
										IAccessInfo2 val8 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateAccessInfo(val7, (AccessFlag)2, guidApp, guid);
										nodes.Add(APEnvironment.CrossReferenceService.CreateNode(stText, (IAccessInfo)(object)val8, val6, val5, (CrossRefSearchType)2, (CrossRefOccurence)2, (CrossReferenceMatchType)1));
									}
								}
							}
							for (int j = 0; j < item.Outputs.Count; j++)
							{
								IEnumerable<ICFCConnection> outputConnections = (item as AbstractCFCElement).GetOutputConnections(j);
								ICFCItem obj2 = item.Texts[j + item.Inputs.Count];
								ICFCText val9 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
								stText = val9.Text;
								if (outputConnections.Any() || !matcher(stText))
								{
									continue;
								}
								ISignature val10 = null;
								val10 = ((!(item is CFCInputElement)) ? GetSignature(proj.Handle, guid, ((ICFCText)/*isinst with value type is only supported in some contexts*/).Text) : GetSignatureByIdentifier(guid, stText));
								if (val10 != null)
								{
									IVariable val11 = val10.All.FirstOrDefault((IVariable p) => p.OrgName.Equals(stText, StringComparison.InvariantCultureIgnoreCase));
									if (val11 != null)
									{
										ISourcePosition val12 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateSourcePosition(proj.Handle, guid, ((ICFCItem)val9).Id, (short?)null, (short)stText.Length);
										IAccessInfo2 val13 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateAccessInfo(val12, (AccessFlag)1, guidApp, guid);
										nodes.Add(APEnvironment.CrossReferenceService.CreateNode(stText, (IAccessInfo)(object)val13, val11, val10, (CrossRefSearchType)2, (CrossRefOccurence)2, (CrossReferenceMatchType)1));
									}
								}
							}
						}
						if (item.Parameters == null || !((Enum)searchType).HasFlag((Enum)(object)(CrossRefSearchType)2))
						{
							continue;
						}
						int handle = proj.Handle;
						ICFCItem obj3 = item.Texts[item.Inputs.Count + item.Outputs.Count];
						ISignature signature = GetSignature(handle, guid, ((ICFCText)((obj3 is ICFCText) ? obj3 : null)).Text);
						if (signature == null)
						{
							continue;
						}
						foreach (ICFCParameter item2 in (IEnumerable)item.Parameters)
						{
							ICFCParameter para = item2;
							if (matcher(para.Identifier))
							{
								IVariable val14 = signature.AllInputs.FirstOrDefault((IVariable p) => p.OrgName.Equals(para.Identifier, StringComparison.InvariantCultureIgnoreCase));
								if (val14 != null)
								{
									ISourcePosition val15 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateSourcePosition(proj.Handle, guid, ((ICFCItem)para).Id, (short?)null, (short)para.Identifier.Length);
									IAccessInfo2 val16 = ((ICrossReferenceService)APEnvironment.CrossReferenceService).CreateAccessInfo(val15, (AccessFlag)2, guidApp, guid);
									nodes.Add(APEnvironment.CrossReferenceService.CreateNode(para.Identifier, (IAccessInfo)(object)val16, val14, signature, (CrossRefSearchType)2, (CrossRefOccurence)2, (CrossReferenceMatchType)1));
								}
							}
						}
					}
				}
			}
		}
		if (typeof(IPropertyObject).IsAssignableFrom(mos.ObjectType))
		{
			Guid[] subObjectGuids = mos.SubObjectGuids;
			foreach (Guid guid2 in subObjectGuids)
			{
				IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(proj.Handle, guid2);
				CreateCrossRefNode(matcher, nodes, proj, guidApp, guid2, guidObject, metaObjectStub, searchType);
			}
		}
	}

	private static ISignature GetSignature(int nProjectHandle, Guid guidObject, string stName)
	{
		ISignature result = null;
		ISignature[] array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, guidObject, stName);
		if (array != null && array.Length != 0)
		{
			result = array.FirstOrDefault();
		}
		return result;
	}

	private static ISignature GetSignatureByIdentifier(Guid guidObject, string stIdentifier)
	{
		ISignature result = null;
		IPreCompileContext val = null;
		((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref val);
		if (val != null)
		{
			IIdentifierInfo[] identifierInfo = val.GetIdentifierInfo(guidObject, stIdentifier);
			if (identifierInfo != null && identifierInfo.Length != 0)
			{
				result = identifierInfo[0].Signature;
			}
		}
		return result;
	}

	public IEnumerable<ICrossReferenceNode> GetAdditionalCrossReferences(string stName, Guid guidObject, CrossRefSearchType searchType, CrossRefOccurence occurence, CrossReferenceMatchType matchType, Guid guidApplication = default(Guid))
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		Predicate<string> matcher = (string s) => stName.Equals(s, StringComparison.OrdinalIgnoreCase);
		return GetAdditionalCrossReferences(matcher, guidObject, searchType, occurence, matchType, guidApplication);
	}

	public IEnumerable<ICrossReferenceNode> GetAdditionalCrossReferences(Regex regex, Guid guidObject, CrossRefSearchType searchType, CrossRefOccurence occurence, CrossReferenceMatchType matchType, Guid guidApplication = default(Guid))
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		return GetAdditionalCrossReferences(regex.IsMatch, guidObject, searchType, occurence, matchType, guidApplication);
	}
}
