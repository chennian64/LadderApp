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

[TypeGuid("{1A1B50C5-D33B-4F1B-ADD3-95683C0E486B}")]
public class AlarmClassRefactoringSupport : ISupportExternalRefactoring
{
	public bool Supports(Type operation, Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(AbstractAlarmClassObject).IsAssignableFrom(objectType) && (embeddedObjectTypes == null || embeddedObjectTypes.Length == 0))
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
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Invalid comparison between I4 and Unknown
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		//IL_0105: Invalid comparison between Unknown and I4
		//IL_01d2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d5: Invalid comparison between Unknown and I4
		//IL_0107: Unknown result type (might be due to invalid IL or missing references)
		//IL_010a: Invalid comparison between Unknown and I4
		//IL_02ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ed: Invalid comparison between Unknown and I4
		//IL_01d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_01da: Invalid comparison between Unknown and I4
		//IL_02ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_02f2: Invalid comparison between Unknown and I4
		Dictionary<long, object> dictionary = new Dictionary<long, object>();
		IDictionary<long, ICrossRefCollection> dictionary2 = crossReferences.SplitByPositionId();
		AbstractAlarmClassObject abstractAlarmClassObject = mo.Object as AbstractAlarmClassObject;
		bool result = false;
		IRefactoringHelper helper = APEnvironment.RefactoringService.Helper;
		IRefactoringHelper3 val = (IRefactoringHelper3)(object)((helper is IRefactoringHelper3) ? helper : null);
		if (val != null)
		{
			Dictionary<int, object> dictionary3 = new Dictionary<int, object>();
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
					EmbeddedSubelement val2 = (EmbeddedSubelement)0;
					int num = 0;
					int num2 = 0;
					int num3 = 0;
					byte byCol = 0;
					((IEditorPositionCalculator)Utils.EditorPositionCalculator).DetermineEditorPosition((EditorPosition)((IMessage)item).Position, ref val2, ref num, ref byCol);
					if (4 == (int)val2)
					{
						Utils.EditorPositionCalculator.DetermineEditorPosition((EditorPosition)((IMessage)item).Position, ref val2, ref num2, ref num3, ref byCol);
					}
					IRefactoringOperation obj = value[item];
					IRefactoringRenameOperation val3 = (IRefactoringRenameOperation)(object)((obj is IRefactoringRenameOperation) ? obj : null);
					if (val3 != null)
					{
						if ((int)val2 != 1)
						{
							if ((int)val2 == 4 && abstractAlarmClassObject.NotificationActions[num2].Executable is ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation && !dictionary.ContainsKey(key) && supportsRefactoringRenameOperation.Rename(val3, item))
							{
								result = true;
								dictionary.Add(key, null);
							}
						}
						else
						{
							IAlarmNotificationAction obj2 = abstractAlarmClassObject.NotificationActions[num];
							if (obj2.Executable is ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation2 && !dictionary.ContainsKey(key) && supportsRefactoringRenameOperation2.Rename(val3, item))
							{
								result = true;
								dictionary.Add(key, null);
							}
							if (obj2 is ISupportsRefactoringRenameOperation supportsRefactoringRenameOperation3 && !dictionary.ContainsKey(key) && supportsRefactoringRenameOperation3.Rename(val3, item, byCol))
							{
								result = true;
								dictionary.Add(key, null);
							}
						}
					}
					if (value[item] is IRefactoringRemoveVariableOperation)
					{
						bool bDeleteObject = false;
						ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation = null;
						if ((int)val2 != 1)
						{
							if ((int)val2 == 4 && abstractAlarmClassObject.NotificationActions[num2].Executable is ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation2 && !dictionary.ContainsKey(key) && supportsRefactoringRemoveOperation2.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject))
							{
								result = true;
								dictionary.Add(key, null);
							}
						}
						else
						{
							IAlarmNotificationAction obj3 = abstractAlarmClassObject.NotificationActions[num];
							if (obj3.Executable is ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation3 && !dictionary.ContainsKey(key) && supportsRefactoringRemoveOperation3.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject))
							{
								result = true;
								dictionary.Add(key, null);
								if (bDeleteObject && !dictionary3.ContainsKey(num))
								{
									dictionary3.Add(num, null);
								}
							}
							if (obj3 is ISupportsRefactoringRemoveOperation supportsRefactoringRemoveOperation4 && !dictionary.ContainsKey(key) && supportsRefactoringRemoveOperation4.Remove(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item, out bDeleteObject))
							{
								result = true;
								dictionary.Add(key, null);
							}
						}
					}
					if (!(value[item] is IRefactoringAddVariableOperation) && !(value[item] is IRefactoringReorderVariablesOperation))
					{
						continue;
					}
					ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation = null;
					if ((int)val2 != 1)
					{
						if ((int)val2 == 4 && abstractAlarmClassObject.NotificationActions[num2].Executable is ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation2 && !dictionary.ContainsKey(key) && supportsGenericRefactoringOperation2.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item))
						{
							result = true;
							dictionary.Add(key, null);
						}
						continue;
					}
					IAlarmNotificationAction obj4 = abstractAlarmClassObject.NotificationActions[num];
					if (obj4.Executable is ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation3 && !dictionary.ContainsKey(key) && supportsGenericRefactoringOperation3.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item))
					{
						result = true;
						dictionary.Add(key, null);
					}
					if (obj4 is ISupportsGenericRefactoringOperation supportsGenericRefactoringOperation4 && !dictionary.ContainsKey(key) && supportsGenericRefactoringOperation4.Refactor(val, refactoringEvent, crossReferences2, mo.ObjectGuid, item))
					{
						result = true;
						dictionary.Add(key, null);
					}
				}
			}
			if (0 < dictionary3.Count)
			{
				List<int> list = new List<int>();
				list.AddRange(dictionary3.Keys);
				list.Sort();
				int[] array = list.ToArray();
				for (int num4 = array.Length - 1; num4 >= 0; num4--)
				{
					abstractAlarmClassObject.RemoveNotificationActionAt(array[num4]);
				}
			}
		}
		return result;
	}
}
