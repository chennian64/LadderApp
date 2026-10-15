using System;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

public interface ICommandExecutor
{
	bool OfflineOnly { get; }

	bool Can();

	bool Is();

	void Do(Action<IUndoableAction> action);
}
internal interface ICommandExecutor<T>
{
	bool OfflineOnly { get; }

	bool Can(T data);

	bool Is(T data);

	void Do(T data, Action<IUndoableAction> action);
}
