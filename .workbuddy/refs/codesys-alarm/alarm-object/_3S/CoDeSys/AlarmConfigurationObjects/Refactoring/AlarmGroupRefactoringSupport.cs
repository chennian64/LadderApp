using System;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;

[TypeGuid("{C8FB61AE-C44B-4486-8B39-D4F8620535B7}")]
public class AlarmGroupRefactoringSupport : ISupportExternalRefactoring
{
	public bool Supports(Type operation, Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(AlarmGroupObject).IsAssignableFrom(objectType) && (embeddedObjectTypes == null || embeddedObjectTypes.Length == 0))
		{
			if (!typeof(IRefactoringRenameSignatureOperation).IsAssignableFrom(operation) && !typeof(IRefactoringRenameVariableOperation).IsAssignableFrom(operation) && !typeof(IRefactoringRemoveVariableOperation).IsAssignableFrom(operation) && !typeof(IRefactoringAddVariableOperation).IsAssignableFrom(operation))
			{
				return typeof(IRefactoringReorderVariablesOperation).IsAssignableFrom(operation);
			}
			return true;
		}
		return false;
	}

	public bool Perform(RefactoringExecutionPerformerEventArgs refactoringEvent, IMetaObject mo, ICrossRefCollection crossReferences)
	{
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_01af: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b4: Invalid comparison between Unknown and I8
		//IL_00e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e7: Invalid comparison between Unknown and I4
		//IL_02ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_02bf: Invalid comparison between Unknown and I8
		//IL_01f8: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fb: Invalid comparison between Unknown and I4
		//IL_0301: Unknown result type (might be due to invalid IL or missing references)
		//IL_0304: Invalid comparison between Unknown and I4
		Dictionary<long, object> dictionary = new Dictionary<long, object>();
		IDictionary<long, ICrossRefCollection> dictionary2 = crossReferences.SplitByPositionId();
		AlarmGroupObject alarmGroupObject = mo.Object as AlarmGroupObject;
		bool flag = false;
		IRefactoringHelper helper = APEnvironment.RefactoringService.Helper;
		IRefactoringHelper3 val = (IRefactoringHelper3)(object)((helper is IRefactoringHelper3) ? helper : null);
		if (val != null)
		{
			foreach (ICrossRefCollection value in dictionary2.Values)
			{
				if (value == null)
				{
					continue;
				}
				foreach (ICrossReferenceNode item in (IEnumerable<ICrossReferenceNode>)value)
				{
					ICrossRefCollection crossReferences2 = ((IRefactoringHelper)val).CreateCrossRefCollection((IEnumerable<ICrossReferenceNode>)(object)new ICrossReferenceNode[1] { item }, value[item]);
					long key = PositionHelper.CombinePosition(((IMessage)item).Position, ((IMessage)item).PositionOffset);
					EditorPosition val2 = (EditorPosition)((IMessage)item).Position;
					EmbeddedSubelement val3 = (EmbeddedSubelement)0;
					int iRowIdentifier = 0;
					byte byCol = 0;
					((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition(val2, ref val3, ref iRowIdentifier, ref byCol);
					IRefactoringOperation obj = value[item];
					IRefactoringRenameOperation val4 = (IRefactoringRenameOperation)(object)((obj is IRefactoringRenameOperation) ? obj : null);
					if (val4 != null)
					{
						ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation = null;
						if ((int)val3 != 0)
						{
							if ((int)val3 == 3)
							{
								int num = FindRow(iRowIdentifier, alarmGroupObject);
								if (0 <= num)
								{
									IAlarm[] alarms = alarmGroupObject.Alarms;
									if (alarms[num] is ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation2 && !dictionary.ContainsKey(key) && supportsRefactoringRenameOperation2.Rename(val4, item, byCol))
									{
										dictionary.Add(key, null);
										flag = true;
									}
									if (alarms[num].ObservationType is ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation3 && !dictionary.ContainsKey(key))
									{
										flag |= supportsRefactoringRenameOperation3.Rename(val4, item);
										dictionary.Add(key, null);
									}
								}
							}
						}
						else
						{
							supportsRefactoringRenameOperation = alarmGroupObject;
							if (supportsRefactoringRenameOperation != null && !dictionary.ContainsKey(key))
							{
								flag |= supportsRefactoringRenameOperation.Rename(val4, item);
								dictionary.Add(key, null);
							}
						}
					}
					if (value[item] is IRefactoringRemoveVariableOperation)
					{
						bool bDeleteObject = false;
						ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation = null;
						if ((long)val2 == 101)
						{
							supportsRefactoringRemoveOperation = alarmGroupObject;
							if (supportsRefactoringRemoveOperation != null && !dictionary.ContainsKey(key) && supportsRefactoringRemoveOperation.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject))
							{
								dictionary.Add(key, null);
								flag = true;
							}
						}
						else if ((int)val3 == 3)
						{
							int num2 = FindRow(iRowIdentifier, alarmGroupObject);
							if (0 <= num2)
							{
								IAlarm[] alarms2 = alarmGroupObject.Alarms;
								if (alarms2[num2] is ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation2 && !dictionary.ContainsKey(key) && supportsRefactoringRemoveOperation2.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject))
								{
									dictionary.Add(key, null);
									flag = true;
								}
								if (alarms2[num2].ObservationType is ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation3 && !dictionary.ContainsKey(key))
								{
									flag |= supportsRefactoringRemoveOperation3.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject);
									dictionary.Add(key, null);
								}
							}
						}
					}
					if (!(value[item] is IRefactoringAddVariableOperation) && !(value[item] is IRefactoringReorderVariablesOperation))
					{
						continue;
					}
					ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation = null;
					if ((long)val2 == 101)
					{
						supportsGenericRefactoringOperation = alarmGroupObject;
						if (supportsGenericRefactoringOperation != null && !dictionary.ContainsKey(key) && supportsGenericRefactoringOperation.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item))
						{
							dictionary.Add(key, null);
							flag = true;
						}
					}
					else
					{
						if ((int)val3 != 3)
						{
							continue;
						}
						int num3 = FindRow(iRowIdentifier, alarmGroupObject);
						if (0 <= num3)
						{
							IAlarm[] alarms3 = alarmGroupObject.Alarms;
							if (alarms3[num3] is ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation2 && !dictionary.ContainsKey(key) && supportsGenericRefactoringOperation2.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item))
							{
								dictionary.Add(key, null);
								flag = true;
							}
							if (alarms3[num3].ObservationType is ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation3 && !dictionary.ContainsKey(key))
							{
								flag |= supportsGenericRefactoringOperation3.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item);
								dictionary.Add(key, null);
							}
						}
					}
				}
			}
		}
		return flag;
	}

	private int FindRow(int iRowIdentifier, AlarmGroupObject alarmGroupObject)
	{
		int result = -1;
		IAlarm[] alarms = alarmGroupObject.Alarms;
		if (alarms != null)
		{
			bool flag = false;
			int num = 0;
			while (!flag && num < alarms.Length)
			{
				if (alarms[num].ID != null)
				{
					flag = iRowIdentifier == alarms[num].ID.GetHashCode();
				}
				if (flag)
				{
					result = num;
				}
				else
				{
					num++;
				}
			}
		}
		return result;
	}
}
