// Prints the `text` to stdout, appends '\n' and flushes the stream in a thread-safe manner.
// Should not be used by the final logger implementation. Useful for debugging.
void print(std::string_view text);

// Helper function, that reverses a singly linked list.
template <class T>
constexpr T* reverse(T* head) noexcept {
  T* list = nullptr;
  while (head) {
    const auto next = head->next;
    head->next = list;
    list = head;
    head = next;
  }
  return list;
}

// =================================================================================================
// Multithreading
// =================================================================================================
// Task: Implement `logger` as a multiple producers, singele consumer queue as efficient as you can.

class logger
{

  struct Node
  {
    std::string msg;
    Node* next;
    Node(std::string m) : msg(std::move(m)), next(nullptr)
    {}
  };

  std::atomic<Node*> head{nullptr};  
  std::mutex cv_mutex;               
  std::condition_variable cv;

  void print_list(const Node* list)
  {
    for (const Node* it = list; it; it = it->next)
    {
      std::fputs(it->msg.c_str(), stdout);
    }
    std::fflush(stdout);
  }


  void free_list(Node* list)
  {
    while (list)
    {
      Node* nxt = list->next;
      delete list;
      list = nxt;
    }
  }


public:


  ~logger()
  {
    Node* list = head.exchange(nullptr);
    while (list)
    {
      Node* next = list->next;
      delete list;
      list = next;
    }
  }

  
  void post(std::string text)
  {
    Node* node = new Node(std::move(text));

    Node* old_head = head.load();
    node->next = old_head;

    while (!head.compare_exchange_weak(node->next, node))
    {}
  
    cv.notify_one();
  }


  void run(std::stop_token stop)
  {
    while (true)
    {
      Node* list = head.exchange(nullptr);

      if (!list)
      {
        std::unique_lock lk(cv_mutex);

        list = head.exchange(nullptr);
        if (!list)
        {
          cv.wait(lk, [&]
            {
              return head.load() != nullptr || stop.stop_requested();
            }
          );
          list = head.exchange(nullptr);
        }
      }

      if (list)
      {
        list = reverse(list); 

        print_list(list);
        free_list(list);
      }

      
      if (stop.stop_requested())
      {
        Node* last = head.exchange(nullptr);
        if (last)
        {
          last = reverse(last);
          for (Node* it = last; it;)
          {
            std::fputs(it->msg.c_str(), stdout);
            Node* nxt = it->next;
            delete it;
            it = nxt;
          }
          std::fflush(stdout);
        }
        return;
      }
    }
  }
};

#define logger logger
