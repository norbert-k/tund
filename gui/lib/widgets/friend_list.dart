import 'package:flutter/material.dart';

import '../core/state.dart';
import '../theme.dart';
import 'layout.dart';

class TundFriendList extends StatelessWidget {
  const TundFriendList({
    super.key,
    required this.friends,
    required this.onCopy,
  });

  final List<Friend> friends;
  final ValueChanged<String> onCopy;

  @override
  Widget build(BuildContext context) {
    return TundPanel(
      padding: const EdgeInsets.symmetric(vertical: 8),
      child: friends.isEmpty
          ? const Center(
              child: Padding(
                padding: EdgeInsets.all(24),
                child: Text(
                  'No friends here yet.\nThey need Tailscale and TunD too.',
                  textAlign: TextAlign.center,
                  style: TextStyle(color: TundColors.muted, height: 1.5),
                ),
              ),
            )
          : ListView.builder(
              itemCount: friends.length,
              itemBuilder: (context, index) =>
                  _FriendRow(friend: friends[index], onCopy: onCopy),
            ),
    );
  }
}

class _FriendRow extends StatelessWidget {
  const _FriendRow({required this.friend, required this.onCopy});

  final Friend friend;
  final ValueChanged<String> onCopy;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(16, 4, 8, 4),
      child: Row(
        children: [
          const Icon(Icons.computer_rounded, color: TundColors.green, size: 20),
          const SizedBox(width: 14),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  friend.name,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    color: TundColors.text,
                    fontWeight: FontWeight.w700,
                  ),
                ),
                Text(
                  friend.address,
                  style: const TextStyle(color: TundColors.muted, fontSize: 13),
                ),
              ],
            ),
          ),
          Text(
            '${friend.ping} ms',
            style: const TextStyle(color: TundColors.muted, fontSize: 13),
          ),
          IconButton(
            tooltip: 'Copy address',
            onPressed: () => onCopy(friend.address),
            icon: const Icon(Icons.copy_rounded, size: 18),
            color: TundColors.muted,
          ),
        ],
      ),
    );
  }
}
